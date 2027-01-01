package io.github.mattlalumiere.waveod

import android.annotation.SuppressLint
import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.graphics.Color
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.FrameLayout
import android.widget.TextView
import androidx.webkit.WebViewAssetLoader
import androidx.webkit.WebViewCompat
import androidx.webkit.WebViewFeature
import org.json.JSONObject

/**
 * The phone and tablet screens (studio/ui/src/phone/, built into the app's assets) in a web view, as ios/Waveod does.
 * The page reaches the paired computer through `Shell`; with none paired it plays its demonstration.
 */
class MainActivity : Activity() {
    private lateinit var shell: Shell
    private lateinit var root: FrameLayout
    private var web: WebView? = null
    private var stopped = false

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)     // live use: the screen stays on
        root = FrameLayout(this)
        setContentView(root)
        keepClearOfSystemBars()
        appearance(light = getPreferences(MODE_PRIVATE).getBoolean("light", false))

        if (!WebViewFeature.isFeatureSupported(WebViewFeature.WEB_MESSAGE_LISTENER) ||
            !WebViewFeature.isFeatureSupported(WebViewFeature.DOCUMENT_START_SCRIPT)
        ) {
            root.addView(TextView(this).apply { setText(R.string.old_webview) })
            return
        }

        val view = WebView(this)
        web = view
        view.setBackgroundColor(Color.TRANSPARENT)
        view.settings.javaScriptEnabled = true
        view.settings.domStorageEnabled = true                              // the page's preferences and layouts
        view.settings.allowFileAccess = false
        view.settings.allowContentAccess = false

        shell = Shell(
            applicationContext,
            onEvent = { json ->
                view.evaluateJavascript("window.dispatchEvent(new CustomEvent('waveod', { detail: $json }))", null)
            },
            onAppearance = { light ->
                getPreferences(MODE_PRIVATE).edit().putBoolean("light", light).apply()
                appearance(light)
            },
        )

        // only the bundled page, at its own origin, gets the bridge; and only its main frame is answered
        WebViewCompat.addWebMessageListener(view, "waveodShell", setOf(ORIGIN)) { _, message, _, isMainFrame, reply ->
            val text = message.data
            if (isMainFrame && text != null) {
                val sent = JSONObject(text)
                shell.message(sent.getString("to"), sent.getJSONObject("body")) { answer ->
                    reply.postMessage(answer.put("id", sent.getInt("id")).toString())
                }
            }
        }
        WebViewCompat.addDocumentStartJavaScript(view, SHIM, setOf(ORIGIN))

        val assets = WebViewAssetLoader.Builder()
            .addPathHandler("/", WebViewAssetLoader.AssetsPathHandler(this))
            .build()
        view.webViewClient = object : WebViewClient() {
            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? =
                assets.shouldInterceptRequest(request.url)

            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                if (isOurs(request.url)) return false
                if (request.url.scheme == "https") {                        // other links open in the browser
                    try {
                        startActivity(Intent(Intent.ACTION_VIEW, request.url))
                    } catch (_: ActivityNotFoundException) {
                        // no browser: nothing to open it with
                    }
                }
                return true
            }
        }
        view.webChromeClient = WebChromeClient()                            // the page's confirm() dialogs

        root.addView(view)
        shell.connect()
        view.loadUrl("$ORIGIN/phone.html")
    }

    /** Back closes the open panel, or the full view; with neither, it leaves the app as usual */
    @Deprecated("Deprecated in Java")
    @Suppress("DEPRECATION")
    override fun onBackPressed() {
        val view = web ?: return super.onBackPressed()
        view.evaluateJavascript(CLOSE_PANEL) { closed -> if (closed != "true") super.onBackPressed() }
    }

    override fun onStop() {
        super.onStop()
        stopped = true
    }

    override fun onStart() {
        super.onStart()
        if (stopped && web != null) shell.connect()
        stopped = false
    }

    override fun onDestroy() {
        web?.destroy()
        super.onDestroy()
    }

    private fun isOurs(url: Uri) = "${url.scheme}://${url.host}" == ORIGIN

    /** Android 15 draws under the system bars; the page's own safe-area padding cannot be relied on here */
    private fun keepClearOfSystemBars() {
        if (Build.VERSION.SDK_INT < 30) {
            root.fitsSystemWindows = true
            return
        }
        root.setOnApplyWindowInsetsListener { view, insets ->
            val bars = insets.getInsets(
                WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout() or WindowInsets.Type.ime(),
            )
            view.setPadding(bars.left, bars.top, bars.right, bars.bottom)
            WindowInsets.CONSUMED
        }
    }

    /** the bars follow the page's theme */
    @Suppress("DEPRECATION")
    private fun appearance(light: Boolean) {
        val colour = if (light) Color.rgb(232, 230, 225) else Color.rgb(10, 10, 9)       // the page's --bg
        root.setBackgroundColor(colour)
        window.statusBarColor = colour
        window.navigationBarColor = colour
        if (Build.VERSION.SDK_INT >= 30) {
            val dark = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or
                WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            window.insetsController?.setSystemBarsAppearance(if (light) dark else 0, dark)
        } else {
            window.decorView.systemUiVisibility = if (light) View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR else 0
        }
    }

    private companion object {
        const val ORIGIN = "https://appassets.androidplatform.net"

        /** closes the top panel, else leaves the full view (Studio.svelte); says whether it did either */
        val CLOSE_PANEL = """
            (() => {
              const panels = document.querySelectorAll('[role="dialog"] button[aria-label]');
              const open = [...panels].at(-1) ?? document.querySelector('.studio > .bar button');
              open?.click();
              return !!open;
            })()
        """.trimIndent()

        /** gives the page the names it uses on iOS (window.webkit.messageHandlers), over the Android listener */
        val SHIM = """
            (() => {
              if (window.top !== window) return;
              const waiting = new Map();
              let next = 0;
              window.waveodShell.onmessage = (event) => {
                const reply = JSON.parse(event.data);
                const call = waiting.get(reply.id);
                if (!call) return;
                waiting.delete(reply.id);
                if ('error' in reply) call.reject(new Error(reply.error));
                else call.resolve(reply.value);
              };
              const handler = (to) => ({
                postMessage: (body) => new Promise((resolve, reject) => {
                  const id = ++next;
                  waiting.set(id, { resolve, reject });
                  window.waveodShell.postMessage(JSON.stringify({ id, to, body }));
                }),
              });
              window.webkit = { messageHandlers: { bridge: handler('bridge'), scan: handler('scan') } };
            })();
        """.trimIndent()
    }
}
