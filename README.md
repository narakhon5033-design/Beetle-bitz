# Beetle Bitz

เกมเลี้ยงด้วงภาพพิกเซล เลี้ยงหนอนให้กลายเป็นด้วง ฝึก แล้วส่งไปสู้ในสังเวียน
repo นี้ห่อเกมเป็นแอป Android และ iOS ด้วย Capacitor และมีระบบหลังบ้านบน Firebase

- **เครื่องเล่นพกพา ESP32 จอกลม:** [handheld/docs/BUILD.th.md](handheld/docs/BUILD.th.md)
- **วิธีพาเกมขึ้นสโตร์ทีละขั้น:** [docs/STORE-LAUNCH.th.md](docs/STORE-LAUNCH.th.md)
- **วิดเจ็ตกล่องเลี้ยงบนหน้าจอมือถือ:** [docs/WIDGET.th.md](docs/WIDGET.th.md)
- เกม: `web/index.html` · สะพานเชื่อม Firebase: `src/bridge.js` · เซิร์ฟเวอร์: `functions/` · กฎฐานข้อมูล: `firestore.rules`

```bash
npm install          # Node 22+
npm run build        # สร้าง web/platform/bridge.js
npm test             # ทดสอบกฎเกมฝั่งเซิร์ฟเวอร์
npm run android      # เปิดใน Android Studio
npm run ios          # เปิดใน Xcode (Mac)
npm run sync-game -- path/to/new-index.html   # อัปเดตตัวเกมเวอร์ชันใหม่
```
