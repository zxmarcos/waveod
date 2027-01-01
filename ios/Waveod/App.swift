import SwiftUI

/// The app shows the phone screens. Launched with `-trial` it runs Spike/spike.py instead and shows what it found
/// (specs/008-ios-app/spike.md).
@main
struct WaveodApp: App {
    @Environment(\.scenePhase) private var phase
    @AppStorage("light") private var light = false      // the page's theme (Bridge "appearance")

    var body: some Scene {
        WindowGroup {
            if ProcessInfo.processInfo.arguments.contains("-trial") {
                TrialView()
            } else {
                WebShell()
                    .ignoresSafeArea()
                    .background(Color(red: 10 / 255, green: 10 / 255, blue: 9 / 255))   // the page's --bg
                    .preferredColorScheme(light ? .light : .dark)
                    .onAppear { UIApplication.shared.isIdleTimerDisabled = true }   // live use: the screen stays on
                    .task { await Bridge.start() }
                    // back from sleep the old connection is usually dead: make a new one rather than wait for it
                    .onChange(of: phase) { old, new in
                        if old == .background && new != .background {
                            Task { await Bridge.start() }
                        }
                    }
            }
        }
    }
}

struct TrialView: View {
    @State private var report = "Running the trial..."

    var body: some View {
        ScrollView {
            Text(report)
                .font(.system(.footnote, design: .monospaced))
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding()
        }
        .task { report = await Self.runTrial() }
    }

    static func runTrial() async -> String {
        await Task.detached {
            let resources = Bundle.main.resourcePath!
            let out = URL.documentsDirectory.appending(path: "trial.txt")
            try? FileManager.default.removeItem(at: out)
            let code = waveod_run_script(resources + "/python", resources + "/app/spike.py", out.path())
            let text = (try? String(contentsOf: out, encoding: .utf8)) ?? "no report"
            return code == 0 ? text : text + "\nthe script did not finish (\(code))"
        }.value
    }
}
