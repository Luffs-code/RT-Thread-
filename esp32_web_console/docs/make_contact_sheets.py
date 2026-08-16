from pathlib import Path
from PIL import Image, ImageDraw, ImageFont


root = Path(__file__).resolve().parent / "qa_render_v1"
pages = sorted(root.glob("page-*.png"), key=lambda p: int(p.stem.split("-")[-1]))
font_path = Path(r"C:\Windows\Fonts\arial.ttf")
font = ImageFont.truetype(str(font_path), 24)

for sheet_index in range(0, len(pages), 4):
    group = pages[sheet_index:sheet_index + 4]
    with Image.open(group[0]) as sample:
        width, height = sample.size
    canvas = Image.new("RGB", (width * 2, height * 2), "#C8CDD2")
    draw = ImageDraw.Draw(canvas)
    for slot, page_path in enumerate(group):
        with Image.open(page_path) as page:
            page_rgb = page.convert("RGB")
        x = (slot % 2) * width
        y = (slot // 2) * height
        canvas.paste(page_rgb, (x, y))
        label = f"Page {int(page_path.stem.split('-')[-1])}"
        draw.rectangle((x + 12, y + 12, x + 130, y + 45), fill="#FFFFFF", outline="#607D8B")
        draw.text((x + 20, y + 16), label, font=font, fill="#263238")
    output = root / f"contact-{sheet_index // 4 + 1}.png"
    canvas.save(output)
    print(output)
