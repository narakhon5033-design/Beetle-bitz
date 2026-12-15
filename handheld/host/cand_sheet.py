# Builds the candidate cards (Thai text) from the renders in out/cand.
import sys
from PIL import Image, ImageDraw, ImageFont
src = sys.argv[1]; dst = sys.argv[2]
F = '/usr/share/fonts/opentype/tlwg/Loma.otf'; FB = '/usr/share/fonts/opentype/tlwg/Loma-Bold.otf'
f_big = ImageFont.truetype(FB, 30); f_mid = ImageFont.truetype(F, 20); f_sm = ImageFont.truetype(F, 17)
INFO = [
 ('atlas', '1. ด้วงกว่างสามเขาแอตลาส', 'Chalcosoma atlas', 'ไทย / อาเซียน', 'สามเขาเหมือนคอเคซัส แต่ตัวเล็กกว่า เขาสั้นและโค้งกว่า สีดำเหลือบเขียว'),
 ('five_horn', '2. ด้วงกว่างห้าเขา', 'Eupatorus gracilicornis', 'ไทย / อาเซียน', 'เขาหัวยาวโค้งเหมือนเคียว อกมีอีก 4 เขา ปีกสีเหลืองน้ำตาล ตัวหน้าดำ'),
 ('elephant', '3. ด้วงช้าง', 'Megasoma elephas', 'เม็กซิโก - อเมริกากลาง', 'ตัวใหญ่ มีขนกำมะหยี่สีน้ำตาลทองทั้งตัว เขาหัวยาวปลายแฉก'),
 ('actaeon', '4. ด้วงแอกเทออน', 'Megasoma actaeon', 'อเมริกาใต้', 'ด้วงที่หนักที่สุดในโลก ตัวหนาใหญ่ ดำด้าน เขาหัวหนาปลายแฉก'),
 ('grant', '5. ด้วงเฮอร์คิวลีสแกรนต์', 'Dynastes granti', 'สหรัฐฯ ตะวันตกเฉียงใต้', 'เฮอร์คิวลีสตัวเล็ก ปีกสีเทาขาวมีจุดดำ เขาอกสั้นกว่า'),
 ('golofa', '6. ด้วงโกโลฟา', 'Golofa porteri', 'อเมริกาใต้ (เทือกเขาแอนดีส)', 'ตัวผอม ขายาว เขาหัวยาวเรียวตั้งขึ้นโค้งไปหลัง มีขนด้านใน'),
 ('goliath', '7. ด้วงโกไลแอท', 'Goliathus goliatus', 'แอฟริกา', 'ด้วงกินดอกไม้ตัวใหญ่ อกขาวลายดำ ปีกน้ำตาลแต้มขาว เขาเล็กรูปตัว Y'),
 ('rainbow', '8. ด้วงคีมสายรุ้ง', 'Phalacrognathus muelleri', 'ออสเตรเลีย / นิวกินี', 'สีเหลือบโลหะ เขียว แดง ทอง คีมโค้งงอนขึ้น'),
 ('metallifer', '9. ด้วงคีมเมทัลลิเฟอร์', 'Cyclommatus metallifer', 'อินโดนีเซีย', 'คีมเรียวยาวเท่าลำตัว สีทองเหลือบเขียว'),
 ('miyama', '10. ด้วงคีมมิยามะ', 'Lucanus maculifemoratus', 'ญี่ปุ่น', 'มีหูยื่นท้ายหัว คีมโค้งมีฟันหลายซี่ ขนสีทองบนตัวสีน้ำตาล'),
 ('mandibularis', '11. ด้วงคีมแมนดิบูลาริส', 'Hexarthrius mandibularis', 'สุมาตรา / บอร์เนียว', 'ด้วงคีมตัวใหญ่ หัวดำ คีมยาวฟันใหญ่ ปีกสีเหลืองอมส้ม'),
 ('golden', '12. ด้วงคีมทอง', 'Allotopus rosenbergi', 'อินโดนีเซีย (ชวา)', 'ปีกสีทองสด หัวและอกดำ คีมยาวโค้งเข้ามีฟันใกล้ปลาย'),
 ('mecynorhina', '13. ด้วงดอกไม้เมซิโนไรนา', 'Mecynorhina torquata', 'แอฟริกา', 'ด้วงดอกไม้ตัวใหญ่สีเขียว ตัวผู้มีเขาแบนแฉก ขาหน้ายาว'),
 ('dicronorhina', '14. ด้วงดอกไม้ดิโครโนไรนา', 'Dicronorhina derbyana', 'แอฟริกาตะวันออก', 'สีเขียวมีแถบครีมบนอกและปีก เขาสั้นงอนขึ้น'),
 ('eudicella', '15. ด้วงดอกไม้ยูดิเซลลา', 'Eudicella gralli', 'แอฟริกากลาง', 'เขียวทอง ขอบปีกเหลือง เขาหัวรูปตัว T ขาหน้ายาว'),
 ('pachnoda', '16. ด้วงดอกไม้ซัน (ด้วงมือใหม่)', 'Pachnoda marginata', 'แอฟริกาตะวันตก', 'ตัวเล็ก สีเหลืองลายดำ เลี้ยงง่ายที่สุด นิยมสำหรับมือใหม่'),
 ('cheirotonus', '17. ด้วงกว่างดาว (สัตว์ป่าคุ้มครอง)', 'Cheirotonus parryi', 'ไทย (ป่าดิบเขา)', 'ไม่มีเขา แต่ขาหน้าตัวผู้ยาวกว่าลำตัว อกเขียว ปีกดำจุดเหลือง'),
 ('violin', '18. ด้วงไวโอลิน (สัตว์ป่าคุ้มครอง)', 'Mormolyce phyllodes', 'ภาคใต้ของไทย / มาเลเซีย', 'แบนมาก ปีกแผ่ออกเป็นรูปไวโอลิน คอและหัวยาวเรียว'),
 ('mouhotia', '19. ด้วงดินมูโฮเทีย (สัตว์ป่าคุ้มครอง)', 'Mouhotia batesi', 'ไทย / อินโดจีน', 'ด้วงดินตัวใหญ่ ดำเหลือบเขียวที่ขอบ อกกลม คีมสั้นแข็งแรง ขายาว'),
]
sizes = {l.split()[0]: (int(l.split()[1]), int(l.split()[2])) for l in open(src + '/list.txt')}
cards = []
for key, th, sci, origin, note in INFO:
    W, H = 700, 470
    c = Image.new('RGB', (W, H), (216, 236, 200)); d = ImageDraw.Draw(c)
    d.rectangle([0, 0, W - 1, H - 1], outline=(90, 120, 80), width=3)
    d.text((18, 12), th, font=f_big, fill=(40, 40, 30))
    d.text((20, 52), sci + '  ·  ' + origin, font=f_sm, fill=(70, 80, 60))
    mn, mx = sizes[key]
    d.text((20, 76), 'ขนาดตัวผู้ %d - %d มม.' % (mn, mx), font=f_sm, fill=(70, 80, 60))
    # the note, wrapped under the side view
    words, lines, cur = note.split(' '), [], ''
    for wd in words:
        t = (cur + ' ' + wd).strip()
        if d.textlength(t, font=f_sm) > 320 and cur: lines.append(cur); cur = wd
        else: cur = t
    lines.append(cur)
    for i, ln in enumerate(lines[:4]): d.text((14, 362 + i * 24), ln, font=f_sm, fill=(50, 60, 40))
    c.paste(Image.open('%s/%s_side.ppm' % (src, key)), (0, 100))
    for i, v in enumerate(['front', 'angle', 'back', 'top']):
        c.paste(Image.open('%s/%s_%s.ppm' % (src, key, v)), (350 + (i % 2) * 175, 100 + (i // 2) * 165))
    for i, lab in enumerate(['หน้า', 'เฉียง', 'หลัง', 'บน']):
        d.text((358 + (i % 2) * 175, 104 + (i // 2) * 165), lab, font=f_sm, fill=(90, 110, 80))
    d.text((10, 104), 'ด้านข้าง', font=f_sm, fill=(90, 110, 80))
    c.save('%s/%s.png' % (dst, key)); cards.append(c)
# all cards on 2 pages
for pg in range(4):
    sheet = Image.new('RGB', (1400, 470 * 3), 'white')
    for i, c in enumerate(cards[pg * 6:pg * 6 + 6]):
        sheet.paste(c, ((i % 2) * 700, (i // 2) * 470))
    sheet.save('%s/candidates_%d.png' % (dst, pg + 1))
# line-up at real relative size: the game's nine, then the twelve
game = ['ญี่ปุ่น', 'กว่างโซ้ง', 'คอเคซัส', 'เฮอร์คิวลีส', 'เนปจูน', 'คีมยีราฟ', 'กระทิงดำ', 'ฟันเลื่อย', 'สมัน']
sheet = Image.new('RGB', (180 * 7, 60 + 150 * 4), (216, 236, 200)); d = ImageDraw.Draw(sheet)
d.text((14, 12), 'เทียบขนาดจริง (ตัวใหญ่ที่สุดที่บันทึกได้)  ·  แถวบน: 9 ตัวที่มีในเกม  ·  ที่เหลือ: ตัวเลือก 1-19', font=f_mid, fill=(40, 40, 30))
items = [('game_%d' % i, game[i]) for i in range(9)] + [(k, str(n + 1)) for n, (k, *_r) in enumerate(INFO)]
# 9 game + 19 candidates = 28 = 4 rows of 7
for i, (k, lab) in enumerate(items):
    x, y = (i % 7) * 180, 50 + (i // 7) * 150
    sheet.paste(Image.open('%s/%s_lineup.ppm' % (src, k)), (x, y))
    d.text((x + 8, y + 118), lab, font=f_sm, fill=(140, 40, 40) if not k.startswith('game') else (40, 60, 40))
sheet.save('%s/lineup.png' % dst)
