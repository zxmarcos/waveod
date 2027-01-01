package io.github.mattlalumiere.waveod

import android.content.Context
import android.hardware.usb.UsbDevice
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiInputPort
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.util.Log
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * The pedal's USB MIDI ports for `waveod_studio/usb/androidmidi.py` (specs/007-android-app/contracts/midi-port.md).
 * Bytes only: Python splits the stream into messages. Android names ports from the device's side, so the app writes
 * to an "input" port and reads from an "output" port.
 */
class MidiBridge(context: Context) {
    private val midi = context.getSystemService(Context.MIDI_SERVICE) as MidiManager
    private val received = ByteArrayOutputStream()
    private var thread: HandlerThread? = null
    private var device: MidiDevice? = null
    private var toPedal: MidiInputPort? = null
    private var fromPedal: MidiOutputPort? = null
    private var removal: MidiManager.DeviceCallback? = null

    // Python sees Java methods, not Kotlin properties: name() and failure() are functions on purpose
    @Volatile
    private var broken = ""
    private var openName = ""

    /** why the port can no longer be trusted, or empty */
    fun failure(): String = broken

    /** the open pedal, as devices() describes it */
    fun name(): String = openName

    /** every MIDI device Android sees, as "name (vvvv:pppp)" */
    fun devices(): Array<String> = infos().map { describe(it) }.toTypedArray()

    /**
     * Opens the pedal; returns why it could not, or an empty string. Android gives no reason when it refuses a port,
     * so it is tried several times (the device may still be settling after being plugged in) and the answer says
     * what Android showed about it.
     */
    fun open(): String {
        var why = ""
        repeat(TRIES) { attempt ->
            why = openOnce()
            if (why.isEmpty()) return ""
            Log.i(TAG, "try ${attempt + 1}: $why")
            Thread.sleep(500)
        }
        return "$why (after $TRIES tries)"
    }

    private fun openOnce(): String {
        close()
        val pedals = infos().filter { isPedal(it) }
        if (pedals.size != 1) {
            return "${if (pedals.isEmpty()) "no pedal" else "more than one pedal"} among the MIDI devices: " +
                (devices().joinToString().ifEmpty { "none" })
        }
        val info = pedals.single()
        val ports = info.ports.joinToString { p ->
            "${if (p.type == MidiDeviceInfo.PortInfo.TYPE_INPUT) "in" else "out"} ${p.portNumber}"
        }
        val seen = "${describe(info)}, ports: ${ports.ifEmpty { "none" }}"
        val inNumber = info.ports.firstOrNull { it.type == MidiDeviceInfo.PortInfo.TYPE_INPUT }?.portNumber
            ?: return "Android lists no MIDI input on the pedal: $seen"
        val outNumber = info.ports.firstOrNull { it.type == MidiDeviceInfo.PortInfo.TYPE_OUTPUT }?.portNumber
            ?: return "Android lists no MIDI output on the pedal: $seen"
        val looper = HandlerThread("waveod-midi").also { it.start() }
        thread = looper
        val handler = Handler(looper.looper)
        val opened = CountDownLatch(1)
        var found: MidiDevice? = null
        midi.openDevice(info, { found = it; opened.countDown() }, handler)
        if (!opened.await(5, TimeUnit.SECONDS)) return fail("Android did not open the pedal within 5 s: $seen")
        val dev = found ?: return fail("Android could not open the pedal: $seen")
        device = dev
        openName = describe(info)
        val from = dev.openOutputPort(outNumber)
        fromPedal = from
        toPedal = dev.openInputPort(inNumber)
        if (from == null || toPedal == null) {
            val refused = listOfNotNull("input".takeIf { toPedal == null }, "output".takeIf { from == null })
            return fail("Android refused the pedal's MIDI ${refused.joinToString(" and ")}: $seen")
        }
        synchronized(received) { received.reset() }
        broken = ""
        from.connect(object : MidiReceiver() {
            override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) {
                synchronized(received) {
                    // never drop silently: once over the limit the port is failed and the caller reconnects
                    if (received.size() + count > LIMIT) broken = "more arrived than was read"
                    else received.write(msg, offset, count)
                }
            }
        })
        val watch = object : MidiManager.DeviceCallback() {
            override fun onDeviceRemoved(gone: MidiDeviceInfo) {
                if (gone.id == info.id) broken = "the pedal was unplugged"
            }
        }
        removal = watch
        @Suppress("DEPRECATION")
        midi.registerDeviceCallback(watch, handler)
        return ""
    }

    /** one whole SysEx packet; returns why it was not sent, or an empty string */
    fun send(data: ByteArray): String {
        val port = toPedal ?: return "the port is closed"
        if (broken.isNotEmpty()) return broken
        return try {
            port.send(data, 0, data.size)
            ""
        } catch (e: IOException) {
            broken = "sending failed: ${e.message}"
            broken
        }
    }

    /** the bytes received since the last call */
    fun read(): ByteArray = synchronized(received) {
        val out = received.toByteArray()
        received.reset()
        out
    }

    fun close() {
        removal?.let { midi.unregisterDeviceCallback(it) }
        removal = null
        for (c in listOf(fromPedal, toPedal, device)) {
            try {
                c?.close()
            } catch (_: IOException) {
                // already gone with the device
            }
        }
        fromPedal = null
        toPedal = null
        device = null
        thread?.quitSafely()
        thread = null
    }

    private fun fail(why: String): String {
        close()
        return why
    }

    private fun infos(): List<MidiDeviceInfo> =
        if (Build.VERSION.SDK_INT >= 33) {
            midi.getDevicesForTransport(MidiManager.TRANSPORT_MIDI_BYTE_STREAM).toList()
        } else {
            @Suppress("DEPRECATION")
            midi.devices.toList()
        }

    private fun usb(info: MidiDeviceInfo): UsbDevice? {
        @Suppress("DEPRECATION")
        return info.properties.getParcelable("usb_device")
    }

    private fun describe(info: MidiDeviceInfo): String {
        val label = info.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: "unnamed"
        val device = usb(info) ?: return label
        return "%s (%04x:%04x)".format(label, device.vendorId, device.productId)
    }

    /** by the USB ids, falling back to Studio's name hints */
    private fun isPedal(info: MidiDeviceInfo): Boolean {
        val device = usb(info)
        if (device != null) return device.vendorId == VENDOR && device.productId == PRODUCT
        val label = info.properties.getString(MidiDeviceInfo.PROPERTY_NAME).orEmpty().lowercase()
        return listOf("matribox", "qme", "sonicake").any { it in label }
    }

    private companion object {
        const val VENDOR = 0x84EF
        const val PRODUCT = 0x0282
        const val LIMIT = 1 shl 20
        const val TRIES = 6
        const val TAG = "waveodTrial"
    }
}
