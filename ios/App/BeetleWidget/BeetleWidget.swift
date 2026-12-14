// Home-screen widget drawn like a 3-button virtual pet handheld (iOS 17+).
//
// A moves the cursor, B picks, C goes back (or moves the cursor left on the main screen).
// Moving around the menus happens inside the widget. Picking a care, training or time
// choice opens the game with a beetlebitz:// link and the game runs its own action, so
// prices, rules and minigames stay the same as in the game.
//
// The app writes the snapshot through BeetleWidgetPlugin into the App Group below.
import WidgetKit
import SwiftUI
import AppIntents

private let appGroup = "group.com.beetlebitz.app"
private let ink = Color(red: 0x22 / 255, green: 0x30 / 255, blue: 0x1C / 255)
private let lcd = Color(red: 0xA9 / 255, green: 0xB9 / 255, blue: 0x8C / 255)

// MARK: - data from the game

struct Choice: Decodable { let a: String; let v: String; let l: String }
struct Bar: Decodable { let l: String; let v: Int }
struct Tank: Decodable {
    let i: Int
    let empty: Bool?
    let dead: Bool?
    let n: String?
    let sp: String?
    let st: String?
    let warn: String?
    let bars: [Bar]?
    let acts: [String: [Choice]]?
    let why: [String: String]?
}
struct Snap: Decodable {
    let at: Double
    let clock: String?
    let speed: Int?
    let speeds: [Choice]?
    let tanks: [Tank]
}

enum Menu {
    static let keys = ["stat", "feed", "mist", "clean", "train", "speed", "tank", "game"]
    static let th = ["สถานะ", "ให้อาหาร", "พ่นน้ำ", "ทำความสะอาด", "ฝึกฝน", "ตัวคูณเวลา", "เปลี่ยนตู้", "เปิดเกม"]
}

struct WState {
    var tank = 0, cur = 0, opt = 0
    var mode = "menu", msg = ""
}

enum Shared {
    static var defaults: UserDefaults? { UserDefaults(suiteName: appGroup) }

    static func snap() -> Snap? {
        guard let s = defaults?.string(forKey: "data"), let d = s.data(using: .utf8) else { return nil }
        return try? JSONDecoder().decode(Snap.self, from: d)
    }

    static func tankCount(_ s: Snap?) -> Int { max(1, s?.tanks.count ?? 6) }

    static func load(_ s: Snap?) -> WState {
        let d = defaults
        var st = WState()
        st.tank = (d?.integer(forKey: "tank") ?? 0) % tankCount(s)
        st.cur = (d?.integer(forKey: "cur") ?? 0) % Menu.keys.count
        st.opt = d?.integer(forKey: "opt") ?? 0
        st.mode = d?.string(forKey: "mode") ?? "menu"
        st.msg = d?.string(forKey: "msg") ?? ""
        return st
    }

    static func save(_ st: WState) {
        let d = defaults
        d?.set(st.tank, forKey: "tank"); d?.set(st.cur, forKey: "cur"); d?.set(st.opt, forKey: "opt")
        d?.set(st.mode, forKey: "mode"); d?.set(st.msg, forKey: "msg")
    }

    static func tank(_ s: Snap?, _ i: Int) -> Tank? {
        guard let t = s?.tanks, i >= 0, i < t.count else { return nil }
        return t[i]
    }

    static func opts(_ s: Snap?, _ t: Tank?, _ key: String) -> [Choice] {
        if key == "speed" { return s?.speeds ?? [] }
        return t?.acts?[key] ?? []
    }

    static func why(_ t: Tank?, _ key: String) -> String {
        let w = t?.why?[key] ?? ""
        return w.isEmpty ? "ตอนนี้ใช้ไม่ได้" : w
    }

    static func press(_ b: String) {
        let s = snap()
        var st = load(s)
        let t = tank(s, st.tank)
        switch b {
        case "a":
            if st.mode == "menu" { st.cur = (st.cur + 1) % Menu.keys.count }
            else if st.mode == "sub" { st.opt = (st.opt + 1) % max(1, opts(s, t, Menu.keys[st.cur]).count) }
            else { st.mode = "menu" }
        case "c":
            if st.mode == "menu" { st.cur = (st.cur + Menu.keys.count - 1) % Menu.keys.count }
            else { st.mode = "menu" }
        default:
            if st.mode != "menu" { st.mode = "menu"; break }
            let key = Menu.keys[st.cur]
            if s == nil { st.mode = "msg"; st.msg = "เปิดเกมหนึ่งครั้งเพื่อเชื่อมวิดเจ็ต" }
            else if key == "stat" {
                if t == nil || t?.empty == true { st.mode = "msg"; st.msg = "ตู้ว่าง ซื้อหนอนในเกมก่อน" } else { st.mode = "stat" }
            } else if key == "tank" {
                st.tank = (st.tank + 1) % tankCount(s)
            } else if key != "game" {
                if opts(s, t, key).isEmpty { st.mode = "msg"; st.msg = why(t, key) } else { st.mode = "sub"; st.opt = 0 }
            }
        }
        save(st)
    }

    static func pet(_ i: Int) -> UIImage? {
        guard let box = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: appGroup) else { return nil }
        return UIImage(contentsOfFile: box.appendingPathComponent("widget/t\(i).png").path)
    }

    /// beetlebitz://care?t=..&a=..&v=.. ; the game (src/widget.js) runs the action.
    static func url(_ tank: Int, _ a: String, _ v: String) -> URL {
        var c = URLComponents()
        c.scheme = "beetlebitz"; c.host = "care"
        c.queryItems = [URLQueryItem(name: "t", value: String(tank)), URLQueryItem(name: "a", value: a), URLQueryItem(name: "v", value: v)]
        return c.url ?? URL(string: "beetlebitz://care")!
    }
}

// MARK: - buttons

struct PressButton: AppIntent {
    static var title: LocalizedStringResource = "กดปุ่มเครื่องเลี้ยงด้วง"
    static var isDiscoverable: Bool = false
    @Parameter(title: "ปุ่ม") var button: String
    init() {}
    init(_ b: String) { button = b }
    func perform() async throws -> some IntentResult {
        Shared.press(button)
        return .result()
    }
}

// MARK: - timeline

struct Entry: TimelineEntry {
    let date: Date
    let snap: Snap?
    let st: WState
}

struct Provider: TimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: .now, snap: nil, st: WState()) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) { completion(entry()) }
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) {
        completion(Timeline(entries: [entry()], policy: .never)) // redrawn when the app or a button changes it
    }
    private func entry() -> Entry {
        let s = Shared.snap()
        return Entry(date: .now, snap: s, st: Shared.load(s))
    }
}

// MARK: - drawing

struct HandheldView: View {
    let e: Entry

    private var tank: Tank? { Shared.tank(e.snap, e.st.tank) }
    private var key: String { Menu.keys[e.st.cur] }

    var body: some View {
        HStack(spacing: 8) {
            VStack(spacing: 4) {
                iconRow(0..<4)
                screen
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .background(RoundedRectangle(cornerRadius: 4).fill(lcd))
                    .overlay(RoundedRectangle(cornerRadius: 4).stroke(Color(red: 0.49, green: 0.55, blue: 0.38), lineWidth: 2))
                iconRow(4..<8)
            }
            .padding(6)
            .background(RoundedRectangle(cornerRadius: 16).fill(Color(red: 0.18, green: 0.165, blue: 0.15)))
            VStack(spacing: 2) {
                pad("A", "เลื่อน", url: nil)
                pad("B", "เลือก", url: bURL)
                pad("C", "กลับ", url: nil)
            }
        }
        .foregroundStyle(ink)
        .widgetURL(Shared.url(e.st.tank, "open", ""))
    }

    private var bURL: URL? {
        if e.st.mode == "sub" {
            let o = Shared.opts(e.snap, tank, key)
            if !o.isEmpty { let c = o[e.st.opt % o.count]; return Shared.url(e.st.tank, c.a, c.v) }
        }
        if e.st.mode == "menu" && key == "game" { return Shared.url(e.st.tank, "open", "") }
        return nil
    }

    private func iconRow(_ r: Range<Int>) -> some View {
        HStack(spacing: 2) {
            ForEach(Array(r), id: \.self) { i in
                PixelIcon(name: Menu.keys[i])
                    .fill(i == e.st.cur ? lcd : ink)
                    .padding(2)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .background(RoundedRectangle(cornerRadius: 3).fill(i == e.st.cur ? ink : .clear))
            }
        }
        .padding(1)
        .frame(height: 22)
        .background(RoundedRectangle(cornerRadius: 3).fill(lcd))
    }

    @ViewBuilder private func pad(_ label: String, _ caption: String, url: URL?) -> some View {
        let face = VStack(spacing: 1) {
            Text(label)
                .font(.system(size: 13, weight: .bold, design: .monospaced))
                .foregroundStyle(Color(red: 0.91, green: 0.86, blue: 0.77))
                .frame(width: 32, height: 32)
                .background(Circle().fill(RadialGradient(colors: [Color(red: 0.42, green: 0.4, blue: 0.38), Color(red: 0.16, green: 0.15, blue: 0.13)],
                                                         center: UnitPoint(x: 0.35, y: 0.3), startRadius: 1, endRadius: 22)))
                .overlay(Circle().stroke(Color(red: 0.1, green: 0.09, blue: 0.07), lineWidth: 2))
                .shadow(color: Color(red: 0.23, green: 0.13, blue: 0.06), radius: 0, x: 0, y: 2)
            Text(caption).font(.system(size: 9)).foregroundStyle(Color(red: 0.29, green: 0.16, blue: 0.07))
        }
        .frame(maxHeight: .infinity)
        if let url { Link(destination: url) { face } }
        else { Button(intent: PressButton(label.lowercased())) { face }.buttonStyle(.plain) }
    }

    @ViewBuilder private var screen: some View {
        switch e.st.mode {
        case "stat": statPage
        case "sub", "msg": listPage
        default: petPage
        }
    }

    private var petPage: some View {
        VStack(alignment: .leading, spacing: 1) {
            HStack {
                let sp = e.snap?.speed ?? 1
                Text("ตู้\(e.st.tank + 1)/\(Shared.tankCount(e.snap)) \(sp == 0 ? "หยุด" : "x\(sp)")")
                    .font(.system(size: 11, weight: .bold, design: .monospaced))
                Spacer()
                Text(e.snap?.clock ?? "").font(.system(size: 10))
            }
            .lineLimit(1)
            HStack(spacing: 4) {
                Group {
                    if let img = Shared.pet(e.st.tank), e.snap != nil {
                        Image(uiImage: img).interpolation(.none).resizable().scaledToFit()
                    } else {
                        PixelIcon(name: "tank").fill(ink).padding(6)
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                VStack(alignment: .leading, spacing: 1) {
                    if e.snap == nil {
                        Text("Beetle Bitz").font(.system(size: 13, weight: .bold))
                        Text("เปิดเกมหนึ่งครั้ง\nเพื่อเชื่อมวิดเจ็ต").font(.system(size: 11))
                    } else {
                        Text(tank?.n ?? "ตู้ \(e.st.tank + 1)").font(.system(size: 13, weight: .bold)).lineLimit(1)
                        Text(tank?.st ?? "ตู้ว่าง").font(.system(size: 11)).lineLimit(2)
                        if let w = tank?.warn, !w.isEmpty { Text("! " + w).font(.system(size: 11, weight: .bold)).lineLimit(2) }
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            Text("▶ " + Menu.th[e.st.cur]).font(.system(size: 11, design: .monospaced)).lineLimit(1)
        }
        .padding(.horizontal, 6).padding(.vertical, 3)
    }

    private var statPage: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text("\(tank?.n ?? "") · \(tank?.sp ?? "")").font(.system(size: 12, weight: .bold)).lineLimit(1)
            ForEach(Array((tank?.bars ?? []).prefix(3).enumerated()), id: \.offset) { _, b in
                HStack(spacing: 4) {
                    Text(b.l).font(.system(size: 11)).frame(width: 52, alignment: .leading).lineLimit(1)
                    GeometryReader { g in
                        ZStack(alignment: .leading) {
                            Rectangle().fill(Color(red: 0.58, green: 0.64, blue: 0.46)).border(ink, width: 1)
                            Rectangle().fill(ink).frame(width: max(0, (g.size.width - 4) * CGFloat(min(100, max(0, b.v))) / 100)).padding(2)
                        }
                    }
                    .frame(height: 10)
                    Text("\(b.v)").font(.system(size: 11, design: .monospaced)).frame(width: 28, alignment: .trailing)
                }
            }
            Spacer(minLength: 0)
            if let at = e.snap?.at {
                Text("ข้อมูลเมื่อ " + Date(timeIntervalSince1970: at / 1000).formatted(date: .omitted, time: .shortened)).font(.system(size: 10))
            }
        }
        .padding(.horizontal, 6).padding(.vertical, 3)
    }

    private var listPage: some View {
        VStack(alignment: .leading, spacing: 1) {
            if e.st.mode == "msg" {
                Text(Menu.th[e.st.cur]).font(.system(size: 12, weight: .bold))
                Text(e.st.msg).font(.system(size: 12))
                Spacer(minLength: 0)
                Text("กดปุ่มใดก็ได้เพื่อกลับ").font(.system(size: 10))
            } else {
                let o = Shared.opts(e.snap, tank, key)
                let sel = o.isEmpty ? 0 : e.st.opt % o.count
                let from = max(0, min(sel - 1, o.count - 4))
                Text(Menu.th[e.st.cur] + (key == "speed" ? "" : " · " + (tank?.n ?? ""))).font(.system(size: 12, weight: .bold)).lineLimit(1)
                ForEach(Array(o.enumerated()).filter { $0.offset >= from && $0.offset < from + 4 }, id: \.offset) { i, c in
                    Text((i == sel ? "▶ " : "   ") + c.l).font(.system(size: 12)).lineLimit(1)
                }
                Spacer(minLength: 0)
                Text("A เลื่อน · B ทำเลย (เปิดเกม) · C กลับ").font(.system(size: 10)).lineLimit(1)
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(.horizontal, 6).padding(.vertical, 3)
    }
}

struct BeetleWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "BeetleWidget", provider: Provider()) { e in
            HandheldView(e: e)
                .containerBackground(for: .widget) {
                    LinearGradient(colors: [Color(red: 0.89, green: 0.64, blue: 0.28), Color(red: 0.72, green: 0.39, blue: 0.12)],
                                   startPoint: .topLeading, endPoint: .bottomTrailing)
                }
        }
        .configurationDisplayName("กล่องเลี้ยงด้วง")
        .description("ดูตู้เลี้ยง ให้อาหาร พ่นน้ำ ทำความสะอาด ฝึกฝน และปรับตัวคูณเวลา จากหน้าจอหลัก")
        .supportedFamilies([.systemMedium, .systemLarge])
    }
}

@main
struct BeetleWidgetBundle: WidgetBundle {
    var body: some Widget { BeetleWidget() }
}
