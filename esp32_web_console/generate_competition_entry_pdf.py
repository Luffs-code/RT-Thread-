from pathlib import Path

from reportlab.graphics import renderPDF
from reportlab.graphics.barcode import createBarcodeDrawing
from reportlab.lib.colors import HexColor, white
from reportlab.lib.pagesizes import A4
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas


ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "output" / "pdf" / "AI_Plant_Doctor_Competition_Entry.pdf"
FONT = Path(r"C:\Windows\Fonts\simhei.ttf")

WIFI_NAME = "PlantDoctor-ESP32"
WIFI_PASSWORD = "12345678"
CONSOLE_URL = "http://192.168.4.1"
WIFI_PAYLOAD = f"WIFI:T:WPA;S:{WIFI_NAME};P:{WIFI_PASSWORD};;"

INK = HexColor("#17211C")
MUTED = HexColor("#59645E")
LINE = HexColor("#CBD3CE")
GREEN = HexColor("#176B45")
GREEN_SOFT = HexColor("#E7F1EB")
GOLD_SOFT = HexColor("#FFF5D9")
GOLD = HexColor("#B98518")


def qr_drawing(value: str, size: float):
    return createBarcodeDrawing(
        "QR",
        value=value,
        barLevel="H",
        barBorder=4,
        width=size,
        height=size,
    )


def draw_text(c: canvas.Canvas, x: float, y: float, text: str,
              size: float, color=INK, font="SimHei") -> None:
    c.setFont(font, size)
    c.setFillColor(color)
    c.drawString(x, y, text)


def draw_step(c: canvas.Canvas, x: float, y: float, width: float,
              height: float, number: str, title: str, payload: str,
              rows: list[tuple[str, str]]) -> None:
    c.setStrokeColor(LINE)
    c.setLineWidth(0.8)
    c.roundRect(x, y, width, height, 6, stroke=1, fill=0)

    circle_x = x + 28
    circle_y = y + height - 31
    c.setFillColor(GREEN)
    c.circle(circle_x, circle_y, 14, stroke=0, fill=1)
    c.setFillColor(white)
    c.setFont("SimHei", 13)
    c.drawCentredString(circle_x, circle_y - 4.5, number)
    draw_text(c, x + 50, circle_y - 5, title, 14)

    qr_size = 190
    qr_x = x + (width - qr_size) / 2
    qr_y = y + 112
    renderPDF.draw(qr_drawing(payload, qr_size), c, qr_x, qr_y)

    box_x = x + 18
    box_y = y + 22
    box_w = width - 36
    box_h = 76
    c.setFillColor(GREEN_SOFT)
    c.roundRect(box_x, box_y, box_w, box_h, 3, stroke=0, fill=1)

    row_y = box_y + box_h - 27
    for label, value in rows:
        draw_text(c, box_x + 13, row_y, label, 9.5, MUTED)
        draw_text(c, box_x + 70, row_y, value, 10.5)
        row_y -= 25


def build_pdf() -> None:
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    pdfmetrics.registerFont(TTFont("SimHei", str(FONT)))

    page_w, page_h = A4
    c = canvas.Canvas(str(OUTPUT), pagesize=A4, pageCompression=1)
    c.setTitle("AI植物医生 - 国赛手机控制台入口")
    c.setAuthor("AI Plant Doctor")

    c.setFillColor(GREEN)
    c.rect(0, page_h - 9, page_w, 9, stroke=0, fill=1)

    draw_text(c, 43, page_h - 60, "AI PLANT DOCTOR", 10, GREEN)
    draw_text(c, 43, page_h - 91, "AI植物医生 · 手机控制台", 24)

    badge_x = page_w - 151
    badge_y = page_h - 87
    c.setFillColor(GOLD_SOFT)
    c.rect(badge_x, badge_y, 108, 25, stroke=0, fill=1)
    c.setFillColor(GOLD)
    c.rect(badge_x, badge_y, 3, 25, stroke=0, fill=1)
    draw_text(c, badge_x + 12, badge_y + 8, "国赛演示入口", 9.5, HexColor("#6F4C08"))

    c.setStrokeColor(LINE)
    c.line(43, page_h - 113, page_w - 43, page_h - 113)

    card_y = 305
    card_h = 405
    card_gap = 18
    card_w = (page_w - 86 - card_gap) / 2
    draw_step(
        c, 43, card_y, card_w, card_h, "1", "连接设备 Wi-Fi",
        WIFI_PAYLOAD,
        [("名称", WIFI_NAME), ("密码", WIFI_PASSWORD)],
    )
    draw_step(
        c, 43 + card_w + card_gap, card_y, card_w, card_h, "2", "打开控制台",
        CONSOLE_URL,
        [("固定地址", CONSOLE_URL), ("刷新周期", "2 秒")],
    )

    c.setStrokeColor(LINE)
    c.line(43, 273, page_w - 43, 273)
    draw_text(c, 43, 247, "现场提示：", 10.5)
    draw_text(c, 101, 247, "连接后若提示网络无法访问互联网，请选择“仍然连接”。", 10, MUTED)
    draw_text(c, 43, 226, "控制台通常会自动弹出；未弹出时扫描右侧二维码或手动输入固定地址。", 10, MUTED)

    draw_text(c, 43, 54, "设备本地入口，上电后地址保持不变", 8.5, MUTED)
    footer = "传感监测 · AI诊断 · 灌溉控制"
    c.setFont("SimHei", 8.5)
    footer_width = pdfmetrics.stringWidth(footer, "SimHei", 8.5)
    draw_text(c, page_w - 43 - footer_width, 54, footer, 8.5, MUTED)

    c.showPage()
    c.save()
    print(OUTPUT)


if __name__ == "__main__":
    build_pdf()
