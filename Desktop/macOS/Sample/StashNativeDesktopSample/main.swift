//
//  main.swift
//  StashNativeDesktopSample
//
//  AppKit sample for the macOS desktop host. Run with `swift run StashNativeDesktopSample`
//  from Desktop/, or `-stash-auto <local|sizes|remote|secure> [-stash-url <url>]` for a proof run.
//  The executable carries Info.plist (com.stash.native.desktop, the SDK version) in its
//  __TEXT,__info_plist section, so it has a bundle identifier without an app bundle.
//

import AppKit
import StashNativeDesktop

func argumentValue(_ name: String) -> String? {
    let args = CommandLine.arguments
    guard let index = args.firstIndex(of: name), index + 1 < args.count else { return nil }
    return args[index + 1]
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var window: SampleWindow?
    private var proof: ProofRunner?

    func applicationDidFinishLaunching(_ notification: Notification) {
        EventLog.shared.install()
        let mainWindow = SampleWindow()
        window = mainWindow
        mainWindow.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
        StashNative.sharedInstance().hostWindow = mainWindow
        StashNative.sharedInstance().prewarm()

        if let mode = argumentValue("-stash-auto") {
            let runner = ProofRunner(mode: mode, remoteUrl: argumentValue("-stash-url"))
            proof = runner
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { runner.start() }
        }
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        true
    }

    func applicationWillTerminate(_ notification: Notification) {
        StashNative.sharedInstance().shutdown()
    }
}

let app = NSApplication.shared
app.setActivationPolicy(.regular)
let delegate = AppDelegate()
app.delegate = delegate
app.run()
