from pathlib import Path

from reportlab.graphics import renderSVG
from reportlab.graphics.barcode import createBarcodeDrawing


OUTPUT_DIR = Path(__file__).resolve().parent / "competition_assets"
QR_CODES = {
    "wifi": "WIFI:T:WPA;S:PlantDoctor-ESP32;P:12345678;;",
    "console": "http://192.168.4.1",
}


def write_qr(name: str, value: str) -> None:
    drawing = createBarcodeDrawing(
        "QR",
        value=value,
        barLevel="H",
        barBorder=4,
        width=900,
        height=900,
    )
    renderSVG.drawToFile(drawing, str(OUTPUT_DIR / f"qr_{name}.svg"))


def main() -> None:
    OUTPUT_DIR.mkdir(exist_ok=True)
    for name, value in QR_CODES.items():
        write_qr(name, value)
        print(f"qr_{name}: {value}")


if __name__ == "__main__":
    main()
