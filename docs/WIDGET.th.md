# วิดเจ็ตกล่องเลี้ยงบนหน้าจอมือถือ

วิดเจ็ตหน้าตาเครื่องเลี้ยงสัตว์ 3 ปุ่ม มีไอคอนเมนูแถวบนและล่าง จอ LCD ตรงกลาง

![ตัวอย่างวิดเจ็ต](img/widget-preview.png)

## เมนู

| แถวบน | | แถวล่าง | |
|---|---|---|---|
| สถานะ | แถบอาหาร ความชื้น เติบโต (หนอน) หรือ อิ่ม พลังงาน บาดเจ็บ (ด้วง) | ฝึกฝน | ATK / DEF / SPD (ด้วงโตเต็มวัย) |
| ให้อาหาร | เลือกอาหาร ♥ คืออาหารที่ชอบ ด้วงโตได้เยลลี่ | ตัวคูณเวลา | หยุด x1 x4 x12 |
| พ่นน้ำ | หนอนและดักแด้ | เปลี่ยนตู้ | วนดูตู้ 1-6 |
| ทำความสะอาด | เปลี่ยนดิน (หนอน) | เปิดเกม | เข้าเกมที่ตู้นี้ |

ปุ่ม **A** เลื่อนเมนู · **B** เลือก · **C** กลับ (ที่หน้าหลัก C เลื่อนเมนูย้อนกลับ)

การเลื่อนเมนู ดูสถานะ และเปลี่ยนตู้ ทำในวิดเจ็ตเลยโดยไม่เปิดเกม
ส่วนการให้อาหาร พ่นน้ำ ทำความสะอาด ฝึกฝน และเปลี่ยนตัวคูณเวลา จะเปิดเกมแล้วทำคำสั่งนั้นทันที
เพราะตัวเกม (ราคา กฎ มินิเกมฝึกฝน) อยู่ในแอป ผลจึงเหมือนกดในเกมทุกอย่าง

ข้อมูลบนวิดเจ็ตคือสภาพตู้ตอนที่เปิดเกมครั้งล่าสุด (อัปเดตทุก 20 วินาทีตอนเปิดเกมอยู่ และตอนออกจากเกม)
ดูเวลาที่ข้อมูลถูกบันทึกได้ในหน้า "สถานะ"

## ไฟล์

- `src/widget.js` ส่งข้อมูลตู้ให้วิดเจ็ต และรับลิงก์ `beetlebitz://care?t=ตู้&a=คำสั่ง&v=ค่า` จากวิดเจ็ต
- `scripts/sync-game.mjs` ใส่ `window.BeetleGame.peek()` ให้วิดเจ็ตอ่านค่าในเกมได้ (รันซ้ำทุกครั้งที่อัปเดตเกม)
- `scripts/widget-icons.mjs` ไอคอนพิกเซลของเมนู แก้ที่นี่แล้วรัน `node scripts/widget-icons.mjs`
- Android: `android/app/src/main/java/com/beetlebitz/app/widget/` และ `res/layout/beetle_widget.xml`
- iOS: `ios/App/App/BeetleWidgetPlugin.swift` และโฟลเดอร์ `ios/App/BeetleWidget/`

## Android

ไม่ต้องมี Android Studio: ทุกครั้งที่ push โค้ด GitHub Actions จะสร้าง APK ทดสอบให้ที่
https://github.com/narakhon5033-design/Beetle-bitz/releases/download/android-test/beetle-bitz.apk

1. เปิดลิงก์ด้านบนในมือถือ Android ดาวน์โหลดแล้วกดติดตั้ง (ถ้าถาม ให้อนุญาต "ติดตั้งแอปที่ไม่รู้จัก" ให้เบราว์เซอร์)
2. เปิดเกมหนึ่งครั้ง
3. กดค้างที่หน้าจอหลัก > วิดเจ็ต > Beetle Bitz > "กล่องเลี้ยงด้วง" (ขนาด 4x3 ปรับขนาดได้)

## iOS (ต้องทำใน Xcode บน Mac ครั้งเดียว, iOS 17 ขึ้นไป)

ฝั่งแอปพร้อมแล้ว แต่ target ของวิดเจ็ตต้องสร้างใน Xcode:

1. `npm install` แล้ว `npm run ios`
2. File > New > Target... > **Widget Extension** ตั้งชื่อ `BeetleWidget`
   เอาติ๊ก "Include Live Activity" และ "Include Configuration App Intent" ออก กด Finish (ถ้าถามเรื่อง Activate scheme กด Activate)
3. ลบไฟล์ .swift ที่ Xcode สร้างให้ในโฟลเดอร์ BeetleWidget แล้วลาก `BeetleWidget.swift` กับ `WidgetIcons.swift` จาก `ios/App/BeetleWidget/` เข้า target BeetleWidget
4. เลือก target **BeetleWidget** > General > Minimum Deployments ตั้งเป็น iOS 17.0
5. Signing & Capabilities: เพิ่ม **App Groups** ชื่อ `group.com.beetlebitz.app` ให้ทั้ง target **App** และ **BeetleWidget**
   (target App มีไฟล์ `App.entitlements` ใส่ไว้แล้ว ส่วน BeetleWidget ใช้ `BeetleWidget/BeetleWidget.entitlements` ได้)
6. Run ลงเครื่อง เปิดเกมหนึ่งครั้ง แล้วกดค้างหน้าจอหลัก > + > Beetle Bitz > เลือกขนาดกลางหรือใหญ่

iPhone ที่ต่ำกว่า iOS 17 ยังเล่นเกมได้ตามปกติ แค่ไม่มีวิดเจ็ต
