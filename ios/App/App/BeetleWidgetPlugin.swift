import Foundation
import Capacitor
import WidgetKit

/// Receives the rearing-box snapshot from the game (src/widget.js) and hands it to the
/// home-screen widget through the shared App Group.
@objc(BeetleWidgetPlugin)
public class BeetleWidgetPlugin: CAPPlugin, CAPBridgedPlugin {
    public let identifier = "BeetleWidgetPlugin"
    public let jsName = "BeetleWidget"
    public let pluginMethods: [CAPPluginMethod] = [
        CAPPluginMethod(name: "update", returnType: CAPPluginReturnPromise)
    ]

    static let appGroup = "group.com.beetlebitz.app"
    private static let png = "data:image/png;base64,"

    @objc func update(_ call: CAPPluginCall) {
        guard let json = call.getString("data"), let raw = json.data(using: .utf8),
              var snap = (try? JSONSerialization.jsonObject(with: raw)) as? [String: Any] else {
            call.reject("data is required")
            return
        }
        guard let defaults = UserDefaults(suiteName: Self.appGroup),
              let box = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: Self.appGroup) else {
            call.reject("App Group \(Self.appGroup) is not set up")
            return
        }
        let dir = box.appendingPathComponent("widget", isDirectory: true)
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        if var tanks = snap["tanks"] as? [[String: Any]] {
            for i in tanks.indices {
                let file = dir.appendingPathComponent("t\(i).png")
                if let img = tanks[i]["img"] as? String, img.hasPrefix(Self.png),
                   let bytes = Data(base64Encoded: String(img.dropFirst(Self.png.count))) {
                    try? bytes.write(to: file, options: .atomic)
                } else {
                    try? FileManager.default.removeItem(at: file)
                }
                tanks[i].removeValue(forKey: "img")
            }
            snap["tanks"] = tanks
        }
        if let out = try? JSONSerialization.data(withJSONObject: snap), let s = String(data: out, encoding: .utf8) {
            defaults.set(s, forKey: "data")
            defaults.set("menu", forKey: "mode") // new data: back to the main screen
            defaults.set(0, forKey: "opt")
        }
        WidgetCenter.shared.reloadAllTimelines()
        call.resolve()
    }
}

/// Bridge view controller that also loads the app's own plugins.
class MainViewController: CAPBridgeViewController {
    override open func capacitorDidLoad() {
        bridge?.registerPluginInstance(BeetleWidgetPlugin())
    }
}
