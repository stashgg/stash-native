//
//  main.swift
//  StashNativeDesktopSample
//
//  AppKit sample for the macOS desktop host. Run with `swift run StashNativeDesktopSample`
//  from Desktop/, or `-stash-auto <local|sizes|remote|secure> [-stash-url <url>]` for a proof run.
//  The executable carries Info.plist (com.stash.native, the SDK version) in its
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
        let menu = NSMenu()
        let appItem = NSMenuItem()
        let appMenu = NSMenu()
        appMenu.addItem(withTitle: "Quit Stash Native SDK", action: #selector(NSApplication.terminate(_:)),
                        keyEquivalent: "q")
        appItem.submenu = appMenu
        menu.addItem(appItem)
        let editItem = NSMenuItem()
        let editMenu = NSMenu(title: "Edit")
        editMenu.addItem(withTitle: "Cut", action: #selector(NSText.cut(_:)), keyEquivalent: "x")
        editMenu.addItem(withTitle: "Copy", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        editMenu.addItem(withTitle: "Paste", action: #selector(NSText.paste(_:)), keyEquivalent: "v")
        editMenu.addItem(withTitle: "Select All", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")
        editItem.submenu = editMenu
        menu.addItem(editItem)
        NSApp.mainMenu = menu
        EventLog.shared.install()
        let mainWindow = SampleWindow()
        window = mainWindow
        mainWindow.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
        StashNative.sharedInstance().hostWindow = mainWindow
        StashNative.sharedInstance().prewarm()

        if CommandLine.arguments.contains("-stash-ui-proof") {
            DispatchQueue.main.asyncAfter(deadline: .now() + 25) {
                print("STASH-UI: RESULT: FAIL (timeout)")
                fflush(stdout)
                exit(1)
            }
        }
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
