from pathlib import Path
from textwrap import wrap

from PIL import Image, ImageDraw, ImageFont
from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK, WD_LINE_SPACING
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor


ROOT = Path(__file__).resolve().parent
ASSETS = ROOT / "assets"
OUTPUT = ROOT / "AI植物医生_ESP32手机端与AI扩展功能详解及答辩问答.docx"

BLUE = "2E74B5"
DARK_BLUE = "1F4D78"
INK = "17211B"
MUTED = "5F6D64"
GREEN = "176B45"
LIGHT_GREEN = "E7F2EB"
LIGHT_BLUE = "E8EEF5"
LIGHT_GRAY = "F4F6F9"
AMBER = "9A5C00"
LIGHT_AMBER = "FFF1D5"
RED = "A4382B"
WHITE = "FFFFFF"
LINE = "D9E0DA"
FONT_WEST = "Calibri"
FONT_EAST = "Microsoft YaHei"
MONO = "Consolas"
USABLE_DXA = 9360


def set_font(run, size=11, bold=None, color=INK, name=FONT_WEST,
             east=FONT_EAST, italic=None):
    run.font.name = name
    run._element.get_or_add_rPr().rFonts.set(qn("w:ascii"), name)
    run._element.get_or_add_rPr().rFonts.set(qn("w:hAnsi"), name)
    run._element.get_or_add_rPr().rFonts.set(qn("w:eastAsia"), east)
    run.font.size = Pt(size)
    run.font.color.rgb = RGBColor.from_string(color)
    if bold is not None:
        run.bold = bold
    if italic is not None:
        run.italic = italic


def set_cell_shading(cell, fill):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = tc_pr.find(qn("w:shd"))
    if shd is None:
        shd = OxmlElement("w:shd")
        tc_pr.append(shd)
    shd.set(qn("w:fill"), fill)


def set_cell_margins(cell, top=80, start=120, bottom=80, end=120):
    tc_pr = cell._tc.get_or_add_tcPr()
    tc_mar = tc_pr.first_child_found_in("w:tcMar")
    if tc_mar is None:
        tc_mar = OxmlElement("w:tcMar")
        tc_pr.append(tc_mar)
    for key, value in (("top", top), ("start", start), ("bottom", bottom), ("end", end)):
        node = tc_mar.find(qn(f"w:{key}"))
        if node is None:
            node = OxmlElement(f"w:{key}")
            tc_mar.append(node)
        node.set(qn("w:w"), str(value))
        node.set(qn("w:type"), "dxa")


def set_table_geometry(table, widths, indent=120):
    table.autofit = False
    table.alignment = WD_TABLE_ALIGNMENT.LEFT
    tbl_pr = table._tbl.tblPr
    layout = tbl_pr.find(qn("w:tblLayout"))
    if layout is None:
        layout = OxmlElement("w:tblLayout")
        tbl_pr.append(layout)
    layout.set(qn("w:type"), "fixed")
    tbl_w = tbl_pr.find(qn("w:tblW"))
    if tbl_w is None:
        tbl_w = OxmlElement("w:tblW")
        tbl_pr.append(tbl_w)
    tbl_w.set(qn("w:w"), str(sum(widths)))
    tbl_w.set(qn("w:type"), "dxa")
    tbl_ind = tbl_pr.find(qn("w:tblInd"))
    if tbl_ind is None:
        tbl_ind = OxmlElement("w:tblInd")
        tbl_pr.append(tbl_ind)
    tbl_ind.set(qn("w:w"), str(indent))
    tbl_ind.set(qn("w:type"), "dxa")
    grid = table._tbl.tblGrid
    for child in list(grid):
        grid.remove(child)
    for width in widths:
        col = OxmlElement("w:gridCol")
        col.set(qn("w:w"), str(width))
        grid.append(col)
    for row in table.rows:
        for index, cell in enumerate(row.cells):
            width = widths[min(index, len(widths) - 1)]
            cell.width = Inches(width / 1440)
            tc_pr = cell._tc.get_or_add_tcPr()
            tc_w = tc_pr.find(qn("w:tcW"))
            if tc_w is None:
                tc_w = OxmlElement("w:tcW")
                tc_pr.append(tc_w)
            tc_w.set(qn("w:w"), str(width))
            tc_w.set(qn("w:type"), "dxa")
            set_cell_margins(cell)
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER


def repeat_table_header(row):
    tr_pr = row._tr.get_or_add_trPr()
    header = OxmlElement("w:tblHeader")
    header.set(qn("w:val"), "true")
    tr_pr.append(header)


def shade_paragraph(paragraph, fill, border=None):
    p_pr = paragraph._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:fill"), fill)
    p_pr.append(shd)
    if border:
        borders = OxmlElement("w:pBdr")
        left = OxmlElement("w:left")
        left.set(qn("w:val"), "single")
        left.set(qn("w:sz"), "18")
        left.set(qn("w:color"), border)
        borders.append(left)
        p_pr.append(borders)


def add_page_field(paragraph):
    paragraph.alignment = WD_ALIGN_PARAGRAPH.RIGHT
    run = paragraph.add_run("第 ")
    set_font(run, 9, color=MUTED)
    for field_name, suffix in (("PAGE", " / "), ("NUMPAGES", " 页")):
        run = paragraph.add_run()
        fld_char = OxmlElement("w:fldChar")
        fld_char.set(qn("w:fldCharType"), "begin")
        instr = OxmlElement("w:instrText")
        instr.set(qn("xml:space"), "preserve")
        instr.text = field_name
        separate = OxmlElement("w:fldChar")
        separate.set(qn("w:fldCharType"), "separate")
        text = OxmlElement("w:t")
        text.text = "1"
        end = OxmlElement("w:fldChar")
        end.set(qn("w:fldCharType"), "end")
        run._r.extend([fld_char, instr, separate, text, end])
        set_font(run, 9, color=MUTED)
        tail = paragraph.add_run(suffix)
        set_font(tail, 9, color=MUTED)


def configure_styles(doc):
    normal = doc.styles["Normal"]
    normal.font.name = FONT_WEST
    normal._element.rPr.rFonts.set(qn("w:eastAsia"), FONT_EAST)
    normal.font.size = Pt(11)
    normal.font.color.rgb = RGBColor.from_string(INK)
    pf = normal.paragraph_format
    pf.space_before = Pt(0)
    pf.space_after = Pt(6)
    pf.line_spacing = 1.25

    specs = {
        "Title": (28, DARK_BLUE, 0, 10),
        "Subtitle": (13, MUTED, 0, 8),
        "Heading 1": (16, BLUE, 18, 10),
        "Heading 2": (13, BLUE, 14, 7),
        "Heading 3": (12, DARK_BLUE, 10, 5),
    }
    for style_name, (size, color, before, after) in specs.items():
        style = doc.styles[style_name]
        style.font.name = FONT_WEST
        style._element.rPr.rFonts.set(qn("w:eastAsia"), FONT_EAST)
        style.font.size = Pt(size)
        style.font.bold = style_name != "Subtitle"
        style.font.color.rgb = RGBColor.from_string(color)
        style.paragraph_format.space_before = Pt(before)
        style.paragraph_format.space_after = Pt(after)
        style.paragraph_format.keep_with_next = True
        style.paragraph_format.line_spacing = 1.15

    code = doc.styles.add_style("Code Block", 1)
    code.font.name = MONO
    code._element.rPr.rFonts.set(qn("w:eastAsia"), FONT_EAST)
    code.font.size = Pt(9)
    code.font.color.rgb = RGBColor.from_string("263238")
    code.paragraph_format.left_indent = Inches(0.12)
    code.paragraph_format.right_indent = Inches(0.08)
    code.paragraph_format.space_before = Pt(3)
    code.paragraph_format.space_after = Pt(7)
    code.paragraph_format.line_spacing = 1.05


def add_numbering(doc, fmt, text):
    numbering = doc.part.numbering_part.element
    abstract_ids = [int(x.get(qn("w:abstractNumId"))) for x in numbering.findall(qn("w:abstractNum"))]
    num_ids = [int(x.get(qn("w:numId"))) for x in numbering.findall(qn("w:num"))]
    abstract_id = max(abstract_ids, default=0) + 1
    num_id = max(num_ids, default=0) + 1
    abstract = OxmlElement("w:abstractNum")
    abstract.set(qn("w:abstractNumId"), str(abstract_id))
    multi = OxmlElement("w:multiLevelType")
    multi.set(qn("w:val"), "singleLevel")
    abstract.append(multi)
    lvl = OxmlElement("w:lvl")
    lvl.set(qn("w:ilvl"), "0")
    start = OxmlElement("w:start")
    start.set(qn("w:val"), "1")
    num_fmt = OxmlElement("w:numFmt")
    num_fmt.set(qn("w:val"), fmt)
    lvl_text = OxmlElement("w:lvlText")
    lvl_text.set(qn("w:val"), text)
    suff = OxmlElement("w:suff")
    suff.set(qn("w:val"), "tab")
    p_pr = OxmlElement("w:pPr")
    tabs = OxmlElement("w:tabs")
    tab = OxmlElement("w:tab")
    tab.set(qn("w:val"), "num")
    tab.set(qn("w:pos"), "540")
    tabs.append(tab)
    ind = OxmlElement("w:ind")
    ind.set(qn("w:left"), "540")
    ind.set(qn("w:hanging"), "270")
    p_pr.extend([tabs, ind])
    lvl.extend([start, num_fmt, lvl_text, suff, p_pr])
    abstract.append(lvl)
    numbering.append(abstract)
    num = OxmlElement("w:num")
    num.set(qn("w:numId"), str(num_id))
    abs_ref = OxmlElement("w:abstractNumId")
    abs_ref.set(qn("w:val"), str(abstract_id))
    num.append(abs_ref)
    numbering.append(num)
    return num_id


def apply_num(paragraph, num_id):
    p_pr = paragraph._p.get_or_add_pPr()
    num_pr = OxmlElement("w:numPr")
    ilvl = OxmlElement("w:ilvl")
    ilvl.set(qn("w:val"), "0")
    num_id_el = OxmlElement("w:numId")
    num_id_el.set(qn("w:val"), str(num_id))
    num_pr.extend([ilvl, num_id_el])
    p_pr.append(num_pr)
    paragraph.paragraph_format.space_after = Pt(4)
    paragraph.paragraph_format.line_spacing = 1.25


def add_bullet(doc, text):
    p = doc.add_paragraph()
    apply_num(p, doc._bullet_num_id)
    set_font(p.add_run(text), 11)
    return p


def add_step(doc, text):
    p = doc.add_paragraph()
    apply_num(p, doc._decimal_num_id)
    set_font(p.add_run(text), 11)
    return p


def add_steps(doc, items):
    """Add one independent numbered sequence that always starts at 1."""
    num_id = add_numbering(doc, "decimal", "%1.")
    for text in items:
        p = doc.add_paragraph()
        apply_num(p, num_id)
        set_font(p.add_run(text), 11)


def add_para(doc, text="", bold_lead=None, color=INK, italic=False, after=6):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(after)
    if bold_lead and text.startswith(bold_lead):
        set_font(p.add_run(bold_lead), 11, bold=True, color=color)
        set_font(p.add_run(text[len(bold_lead):]), 11, color=color, italic=italic)
    else:
        set_font(p.add_run(text), 11, color=color, italic=italic)
    return p


def add_callout(doc, label, text, tone="blue"):
    fill, accent = {
        "blue": (LIGHT_BLUE, BLUE), "green": (LIGHT_GREEN, GREEN),
        "amber": (LIGHT_AMBER, AMBER), "gray": (LIGHT_GRAY, MUTED),
        "red": ("FBE7E3", RED),
    }[tone]
    table = doc.add_table(rows=1, cols=1)
    set_table_geometry(table, [USABLE_DXA])
    cell = table.cell(0, 0)
    set_cell_shading(cell, fill)
    p = cell.paragraphs[0]
    p.paragraph_format.space_after = Pt(0)
    set_font(p.add_run(label + "  "), 10.5, bold=True, color=accent)
    set_font(p.add_run(text), 10.5, color=INK)
    doc.add_paragraph().paragraph_format.space_after = Pt(1)


def add_code(doc, text):
    p = doc.add_paragraph(style="Code Block")
    shade_paragraph(p, "EEF1F3")
    for idx, line in enumerate(text.splitlines()):
        if idx:
            p.add_run().add_break()
        set_font(p.add_run(line), 9, color="263238", name=MONO, east=FONT_EAST)
    return p


def add_table(doc, headers, rows, widths):
    table = doc.add_table(rows=1, cols=len(headers))
    table.style = "Table Grid"
    set_table_geometry(table, widths)
    repeat_table_header(table.rows[0])
    for idx, header in enumerate(headers):
        cell = table.rows[0].cells[idx]
        set_cell_shading(cell, LIGHT_BLUE)
        p = cell.paragraphs[0]
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        set_font(p.add_run(header), 9.5, bold=True, color=DARK_BLUE)
    for row_values in rows:
        cells = table.add_row().cells
        for idx, value in enumerate(row_values):
            p = cells[idx].paragraphs[0]
            p.paragraph_format.space_after = Pt(0)
            p.alignment = WD_ALIGN_PARAGRAPH.CENTER if len(str(value)) < 18 else WD_ALIGN_PARAGRAPH.LEFT
            set_font(p.add_run(str(value)), 9.5)
    set_table_geometry(table, widths)
    doc.add_paragraph().paragraph_format.space_after = Pt(1)
    return table


def draw_centered(draw, box, text, font, fill, spacing=8):
    x1, y1, x2, y2 = box
    max_chars = max(7, int((x2 - x1) / max(font.size * 0.9, 1)))
    lines = []
    for part in text.split("\n"):
        lines.extend(wrap(part, max_chars) or [""])
    heights = [draw.textbbox((0, 0), line, font=font)[3] for line in lines]
    total = sum(heights) + spacing * (len(lines) - 1)
    y = y1 + (y2 - y1 - total) / 2
    for line, height in zip(lines, heights):
        bbox = draw.textbbox((0, 0), line, font=font)
        x = x1 + (x2 - x1 - (bbox[2] - bbox[0])) / 2
        draw.text((x, y), line, font=font, fill=fill)
        y += height + spacing


def create_diagrams():
    ASSETS.mkdir(parents=True, exist_ok=True)
    font_path = Path(r"C:\Windows\Fonts\msyh.ttc")
    font_bold_path = Path(r"C:\Windows\Fonts\msyhbd.ttc")
    regular = ImageFont.truetype(str(font_path), 32)
    small = ImageFont.truetype(str(font_path), 25)
    bold = ImageFont.truetype(str(font_bold_path if font_bold_path.exists() else font_path), 36)

    image = Image.new("RGB", (1800, 930), "white")
    draw = ImageDraw.Draw(image)
    draw.text((70, 40), "AI植物医生扩展系统总体架构", font=bold, fill="#1F4D78")
    boxes = [
        ((60, 190, 390, 430), "传感器与执行器\n土壤 / 温湿度 / 光照\n水泵 / WS2812", "#E7F2EB", "#176B45"),
        ((520, 190, 850, 430), "STM32 + RT-Thread\n采集、自动养护\n模式与安全执行", "#E8EEF5", "#2E74B5"),
        ((980, 190, 1310, 430), "ESP32-S3\nUART桥接、HTTP服务\nAP+STA、网页托管", "#FFF1D5", "#9A5C00"),
        ((1420, 190, 1740, 430), "手机浏览器\n状态显示、模式切换\nAI报告与操作", "#F4F6F9", "#37474F"),
        ((980, 620, 1310, 840), "电脑AI网关\nUDP发现、密钥隔离\n本地规则兜底", "#E8EEF5", "#2E74B5"),
        ((1420, 620, 1740, 840), "通义千问 qwen-plus\n云端综合诊断\n结构化JSON返回", "#E7F2EB", "#176B45"),
    ]
    for box, text, bg, fg in boxes:
        draw.rounded_rectangle(box, radius=18, fill=bg, outline=fg, width=4)
        draw_centered(draw, box, text, regular, fg)
    arrows = [((390, 310), (520, 310), "采样/驱动"), ((850, 310), (980, 310), "UART 115200"),
              ((1310, 310), (1420, 310), "HTTP/JSON"), ((1145, 430), (1145, 620), "局域网HTTP"),
              ((1310, 730), (1420, 730), "HTTPS API")]
    for start, end, label in arrows:
        draw.line([start, end], fill="#607D8B", width=6)
        ex, ey = end
        if end[0] > start[0]:
            draw.polygon([(ex, ey), (ex-18, ey-11), (ex-18, ey+11)], fill="#607D8B")
        else:
            draw.polygon([(ex, ey), (ex-11, ey-18), (ex+11, ey-18)], fill="#607D8B")
        mid = ((start[0] + end[0]) // 2, (start[1] + end[1]) // 2)
        draw.text((mid[0]-55, mid[1]-42), label, font=small, fill="#455A64")
    image.save(ASSETS / "system_architecture.png")

    image = Image.new("RGB", (1800, 1000), "white")
    draw = ImageDraw.Draw(image)
    draw.text((70, 40), "三条关键数据链路", font=bold, fill="#1F4D78")
    flows = [
        ("状态上报", ["传感器", "STM32缓存", "每秒@DATA", "ESP32解析", "/api/status", "网页每2秒刷新"], "#176B45", 180),
        ("控制闭环", ["手机按钮", "POST控制", "ESP32模式校验", "UART命令+Token", "STM32执行", "ACK回显"], "#2E74B5", 470),
        ("AI诊断", ["网页发起", "ESP32数据快照", "发现电脑网关", "网关调用千问", "结构化JSON", "网页展示/降级"], "#9A5C00", 760),
    ]
    for label, nodes, color, y in flows:
        draw.text((70, y+45), label, font=bold, fill=color)
        x = 260
        for i, node in enumerate(nodes):
            box = (x, y, x+220, y+150)
            draw.rounded_rectangle(box, radius=14, fill="#F7F9FA", outline=color, width=4)
            draw_centered(draw, box, node, small, color)
            if i < len(nodes)-1:
                draw.line([(x+220, y+75), (x+250, y+75)], fill=color, width=5)
                draw.polygon([(x+250, y+75), (x+235, y+65), (x+235, y+85)], fill=color)
            x += 250
    image.save(ASSETS / "data_flows.png")


def setup_document():
    doc = Document()
    section = doc.sections[0]
    section.page_width = Inches(8.5)
    section.page_height = Inches(11)
    section.top_margin = Inches(1)
    section.bottom_margin = Inches(1)
    section.left_margin = Inches(1)
    section.right_margin = Inches(1)
    section.header_distance = Inches(0.492)
    section.footer_distance = Inches(0.492)
    section.different_first_page_header_footer = True
    configure_styles(doc)
    doc._bullet_num_id = add_numbering(doc, "bullet", "•")
    doc._decimal_num_id = add_numbering(doc, "decimal", "%1.")

    header = section.header
    p = header.paragraphs[0]
    p.alignment = WD_ALIGN_PARAGRAPH.LEFT
    set_font(p.add_run("AI Plant Doctor  |  ESP32-S3 手机端与 AI 扩展答辩手册"), 9, bold=True, color=MUTED)
    footer = section.footer
    add_page_field(footer.paragraphs[0])
    return doc


def add_cover(doc):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(72)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.add_run("国赛扩展功能技术手册"), 12, bold=True, color=GREEN)
    p.paragraph_format.space_after = Pt(18)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.add_run("AI 植物医生"), 30, bold=True, color=DARK_BLUE)
    p.paragraph_format.space_after = Pt(7)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.add_run("ESP32-S3 手机控制台、STM32 联动与通义千问诊断"), 15, bold=True, color=BLUE)
    p.paragraph_format.space_after = Pt(20)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.add_run("从零理解版 · 系统流程 · 前端基础 · 实机操作 · 评委问答"), 11.5, color=MUTED)
    p.paragraph_format.space_after = Pt(95)
    add_callout(doc, "文档定位", "面向不了解手机前端和网络通信的项目成员。先建立整体图景，再逐层解释代码与协议，最后提供可直接练习的答辩回答。", "green")
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(28)
    set_font(p.add_run("工程版本：ESP32 Arduino Core 3.3.11  |  ESP32-S3-N16R8  |  RT-Thread STM32"), 9.5, color=MUTED)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.add_run("整理日期：2026 年 8 月 5 日"), 9.5, color=MUTED)
    doc.add_page_break()


def add_navigation(doc):
    doc.add_heading("阅读导航", level=1)
    add_callout(doc, "先记住一句话", "STM32 负责可靠采集与执行，ESP32 负责联网和网页，电脑网关负责安全调用通义千问，手机浏览器是操作界面。", "blue")
    items = [
        "项目扩展的目标和最终成果", "必须先懂的前端与通信词汇", "系统总体架构与模块分工",
        "从上电到页面可用的完整流程", "传感器数据如何显示到手机", "手机按钮如何控制 STM32",
        "自动、手动、氛围三种模式", "手机网页前端从零解释", "双网络与固定入口",
        "通义千问 AI 诊断完整链路", "掉电保存、默认值与安全边界", "文件地图与修改方法",
        "国赛现场演示 SOP", "常见故障定位", "评委高频问题与参考回答", "答辩表达模板与术语表"
    ]
    add_steps(doc, items)
    add_callout(doc, "建议学习顺序", "第一次阅读先看第 1、3、4、6、10、15 章；第二次再看第 8 章前端原理和附录接口。", "amber")


def add_project_overview(doc):
    doc.add_heading("1  项目扩展目标与成果", level=1)
    add_para(doc, "原系统以 STM32 为主控，能够采集环境数据并执行植物养护。扩展后的系统没有替换 STM32，而是在其外侧增加 ESP32-S3 作为联网协处理器，再增加手机 Web 控制台和电脑 AI 网关。这样既保留嵌入式控制的实时性，也增加移动交互和大模型诊断能力。")
    doc.add_heading("1.1 扩展后新增了什么", level=2)
    for text in [
        "固定手机入口：连接 PlantDoctor-ESP32 后访问 http://192.168.4.1，不依赖动态分配的网址。",
        "实时数据看板：土壤湿度、空气温度、空气湿度、光照、设备在线状态和 Wi-Fi 状态统一展示。",
        "双向控制：手机切换自动、手动、氛围模式；手动模式控制短时灌溉；氛围模式选择 4 种灯效并调整亮度。",
        "通义千问诊断：基于四项实时传感器数据生成结构化养护建议，云端不可用时保留规则兜底。",
        "安全机制：模式隔离、STM32 离线拒绝、参数范围检查、Token 应答匹配、水泵最长 5 秒、切换模式立即停泵。",
        "比赛可用性：ESP32 同时建立固定本地热点并连接外部热点，现场断网时本地监测和控制仍能运行。"
    ]:
        add_bullet(doc, text)
    doc.add_heading("1.2 这部分的核心价值", level=2)
    add_para(doc, "它不是简单地“给网页加几个按钮”，而是打通了感知、决策、通信、执行和人机交互闭环。评委看到的是手机界面，真正的技术点在于跨芯片协议、状态同步、模式安全、异步 AI 调用和离线降级。")
    add_callout(doc, "答辩边界", "当前产品形态是手机浏览器 Web 控制台，不是已发布到应用商店的原生 App，也不是微信小程序。它的优势是免安装、跨平台、固定入口和短周期可交付。", "amber")
    doc.add_heading("1.3 关键硬件和连线", level=2)
    add_table(doc, ["对象", "连接/参数", "作用"], [
        ("ESP32-S3-N16R8", "16 MB Flash、8 MB OPI PSRAM", "网页托管、Wi-Fi、HTTP、UART、AI转发"),
        ("STM32 TX", "连接 ESP32 GPIO17（RX）", "STM32 向 ESP32 上报遥测与 ACK"),
        ("STM32 RX", "连接 ESP32 GPIO18（TX）", "ESP32 向 STM32 发送控制命令"),
        ("串口", "115200，8N1，共地", "双向文本协议"),
        ("电平", "3.3 V TTL", "不得把 5 V 串口电平直接接入 ESP32"),
    ], [1900, 2700, 4760])


def add_basics(doc):
    doc.add_heading("2  必须先懂的基础词汇", level=1)
    definitions = [
        ("前端（Frontend）", "用户直接看见并操作的页面。本项目的前端就是 index.html 中的 HTML、CSS 和 JavaScript。"),
        ("后端（Backend）", "接收请求并返回数据的程序。本项目中 ESP32 的 WebServer 是设备后端；电脑上的 ai_gateway.js 是 AI 后端。"),
        ("HTML", "定义页面结构，例如标题、传感器卡片、按钮和滑块。可以理解为页面的骨架。"),
        ("CSS", "定义颜色、间距、排版和手机适配。可以理解为页面的外观和布局规则。"),
        ("JavaScript", "负责定时获取数据、更新页面、发送按钮命令和轮询 AI 结果。可以理解为页面的行为逻辑。"),
        ("HTTP", "浏览器和 ESP32 之间的请求/响应协议。GET 用于读状态，POST 用于发控制或启动诊断。"),
        ("API", "程序之间约定好的访问入口，例如 GET /api/status。API 规定地址、方法、参数和返回格式。"),
        ("JSON", "键值结构的数据格式，例如 {\"soil\":35,\"mode\":\"auto\"}，便于网页和设备交换数据。"),
        ("UART", "STM32 与 ESP32 之间的有线串口。它与手机 Wi-Fi 是两条不同的通信链路。"),
        ("AP", "Access Point，热点模式。ESP32 自己建立 PlantDoctor-ESP32，手机直接连接它。"),
        ("STA", "Station，终端模式。ESP32 同时连接外部 PlantAI 网络，用于寻找电脑网关。"),
        ("网关", "电脑上的中间服务。它保存 API Key、调用千问，并在云端故障时执行本地规则。"),
        ("轮询", "页面每隔固定时间主动询问一次状态。本项目状态轮询约 2 秒一次。"),
        ("ACK", "Acknowledgement，应答。STM32 执行命令后回传 ACK，页面才确认指令真正到达执行端。"),
        ("Token", "每条控制命令附带的临时编号，用来把请求和对应 ACK 配对，不是千问 API Key。"),
    ]
    for term, desc in definitions:
        add_para(doc, f"{term}：{desc}", bold_lead=f"{term}：")
    add_callout(doc, "常见误区", "网页在 ESP32 内部，手机只负责显示和发请求；手机没有直接读取传感器，也没有直接驱动水泵。", "red")


def add_architecture(doc):
    doc.add_heading("3  系统总体架构与模块分工", level=1)
    doc.add_picture(str(ASSETS / "system_architecture.png"), width=Inches(6.45))
    p = doc.add_paragraph("图 1  系统总体架构：控制链路与 AI 链路分层")
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.runs[0], 9, color=MUTED, italic=True)
    doc.add_page_break()
    add_table(doc, ["层级", "主要职责", "不负责什么"], [
        ("STM32", "传感器采集、自动策略、模式状态、执行器和最终安全", "不保存云端密钥，不直接提供手机网页"),
        ("ESP32-S3", "Wi-Fi、固定热点、网页、HTTP API、UART桥接、AI任务转发", "不替代 STM32 的实时控制核心"),
        ("手机网页", "显示状态、发送意图、展示诊断结果", "不直接接硬件，不保存 API Key"),
        ("电脑网关", "发现响应、参数校验、千问调用、规则兜底", "不直接控制水泵"),
        ("通义千问", "对传感器快照作综合文字诊断", "不直接访问硬件，也不绕过 STM32 安全逻辑"),
    ], [1450, 4300, 3610])
    add_callout(doc, "设计原则", "联网层可以失效，但本地控制层必须继续可用；AI 可以给建议，但执行权必须留在确定性的嵌入式控制逻辑中。", "green")


def add_boot_flow(doc):
    doc.add_heading("4  从上电到手机页面可用", level=1)
    steps = [
        "STM32 启动 RT-Thread，各传感器线程、控制线程和低优先级遥测线程开始运行。默认控制模式为 AUTO，水泵关闭，氛围效果索引为 0。",
        "STM32 每 1 秒读取各模块缓存，并输出一行 @DATA 遥测。该线程只读缓存，不在打印路径中等待传感器转换，所以不会阻塞主要控制逻辑。",
        "ESP32 初始化调试串口和连接 STM32 的 HardwareSerial，GPIO17/18 以 115200 波特率工作。",
        "ESP32 切换到 WIFI_AP_STA：AP 侧创建 PlantDoctor-ESP32 并固定为 192.168.4.1；STA 侧尝试连接 PlantAI。",
        "ESP32 启动 DNS 捕获和 HTTP WebServer。手机连接固定热点后，系统联网检测请求会被重定向到控制台。",
        "ESP32 持续读取 STM32 串口，解析传感器、模式、灯效、亮度和 ACK，并缓存最新状态。超过 5 秒没有 STM32 数据则标记主控离线。",
        "手机打开 192.168.4.1，ESP32 从 Flash 中返回内嵌网页。网页 JavaScript 每 2 秒 GET /api/status，并把 JSON 写入页面。",
        "若 ESP32 的 STA 接口已进入外部局域网，它每 5 秒广播一次 UDP 发现请求。电脑网关回复地址、端口和云端状态。",
        "用户点击 AI 深度诊断后，ESP32 复制当前传感器快照并创建独立 FreeRTOS 任务，避免长时间云请求卡住网页和 UART。"
    ]
    add_steps(doc, steps)
    add_callout(doc, "上电后的确定性", "即使 PlantAI 没连上，PlantDoctor-ESP32 和 192.168.4.1 仍会启动；因此本地页面、数据查看和 STM32 控制不依赖公网。", "green")


def add_data_flow(doc):
    doc.add_heading("5  传感器数据如何到达手机", level=1)
    doc.add_picture(str(ASSETS / "data_flows.png"), width=Inches(6.45))
    p = doc.add_paragraph("图 2  状态、控制、AI 三条链路")
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.runs[0], 9, color=MUTED, italic=True)
    doc.add_heading("5.1 STM32 统一遥测", level=2)
    add_para(doc, "STM32 的 telemetry_thread_entry 每秒拼出一行可读文本。有效数据才写入对应字段，传感器异常则明确输出 ERROR，不用虚构值填充。典型报文如下：")
    add_code(doc, "@DATA,ADC=1409,SOIL=35,TEMP=26,HUMI=61,LUX=820,\nMODE=AUTO,EFFECT=RAINBRTH,LED=20")
    add_para(doc, "为什么采用文本而不是二进制？比赛阶段文本协议便于串口观察、快速定位和人工复现，字段扩展也直观。代价是效率低于紧凑二进制，但 115200 波特率传输每秒一行，带宽余量非常大。")
    doc.add_heading("5.2 ESP32 解析与在线判断", level=2)
    for text in [
        "ESP32 按换行符收集完整串口行，再搜索 ADC、SOIL、TEMP、HUMI、LUX、MODE、EFFECT、LED 等字段。",
        "最新值保存在 ESP32 RAM 中。lastStm32DataMs 记录最近一次有效数据时间；5 秒无更新时 stm_online=false。",
        "DHT=ERROR 和 LIGHT=ERROR 会转成明确异常状态，网页显示不可用而不是显示旧值或假数据。",
        "ACK 与普通遥测共用串口，但通过 @ACK/@ERR 前缀、命令类型和 Token 区分。"
    ]:
        add_bullet(doc, text)
    doc.add_heading("5.3 ESP32 输出 HTTP JSON", level=2)
    add_code(doc, 'GET /api/status\n\n{\n  "soil":35,"adc":1409,"temp":26.0,"humidity":61,"lux":820,\n  "mode":"auto","pump":false,"ambient_mode":0,\n  "ambient_effect":"RAINBRTH","led_brightness":20,\n  "stm_online":true,"gateway_online":true,"gateway_cloud":true,\n  "ack_token":"12345","ack_ok":true,"ack_code":"@ACK,MODE,AUTO"\n}')
    doc.add_heading("5.4 网页更新 DOM", level=2)
    add_para(doc, "JavaScript 的 refresh() 使用 fetch('/api/status') 获取 JSON。render() 不重新加载整页，而是通过 document.getElementById 找到已有元素并只替换 textContent、className、disabled 和 hidden 等属性。这就是为什么数值可以持续变化而页面不闪烁。")
    add_callout(doc, "2 秒刷新意味着什么", "它不是传感器只每 2 秒采一次。STM32 的采集线程有各自周期，遥测每秒更新一次；网页只是每 2 秒读取 ESP32 当前缓存。", "blue")


def add_control_flow(doc):
    doc.add_heading("6  手机控制 STM32 的完整闭环", level=1)
    add_para(doc, "以“手动浇水 3 秒”为例，实际经过六层，而不是网页直接开泵：")
    steps = [
        "用户必须先切换到手动模式。网页根据 mode 字段只显示手动灌溉区。",
        "点击按钮后，JavaScript POST /api/control，正文为 action=pump_on&duration=3000。",
        "ESP32 检查 STM32 是否在线、当前是否手动模式，并把时长限制在 500~5000 ms。",
        "ESP32 生成基于 millis() 的 Token，发送 esp_pump on 3000 <token> 到 STM32。",
        "STM32 的 esp_pump 命令再次检查模式，然后向控制线程提交请求；控制线程打开水泵并独立计时。",
        "STM32 回传 @ACK,PUMP,ON,<token>。ESP32 解析并在 /api/status 中返回相同 Token，网页才显示“指令已执行”。"
    ]
    add_steps(doc, steps)
    add_table(doc, ["网页 action", "ESP32 转换后的 UART 命令", "允许条件"], [
        ("mode_auto", "esp_mode auto <token>", "STM32 在线"),
        ("mode_manual", "esp_mode manual <token>", "STM32 在线"),
        ("mode_ambient", "esp_mode ambient <token>", "STM32 在线"),
        ("pump_on", "esp_pump on <ms> <token>", "仅手动模式，最长 5 秒"),
        ("pump_off", "esp_pump off <token>", "安全停止命令"),
        ("ambient_set", "esp_ambient set <0-3> <token>", "仅氛围模式"),
        ("ambient_prev/next", "esp_ambient prev/next <token>", "仅氛围模式"),
        ("light_brightness", "esp_light brightness <0-100> <token>", "仅氛围模式"),
        ("ping", "esp_ping <token>", "用于串口往返测试"),
    ], [2200, 4300, 2860])
    add_callout(doc, "双重校验", "网页隐藏不等于安全。ESP32 接口层会拒绝错误模式的请求，STM32 水泵命令还会再次检查手动模式。", "red")


def add_modes(doc):
    doc.add_heading("7  三种模式为什么必须隔离", level=1)
    add_table(doc, ["模式", "页面允许操作", "STM32行为", "切换时安全动作"], [
        ("自动模式", "只看状态，不显示灌溉和灯效调节", "依据传感器执行自动养护和补光策略", "先关闭水泵并重置效果状态"),
        ("手动模式", "仅显示浇水 3 秒、立即停止", "关闭氛围输出，接受受限手动泵请求", "先关闭原有输出，单次最多 5 秒"),
        ("氛围模式", "仅显示灯效、上一种/下一种、亮度", "关闭水泵，运行 WS2812 动画线程", "先关闭水泵并重置动画状态"),
    ], [1550, 2750, 3050, 2010])
    doc.add_heading("7.1 自动模式", level=2)
    add_para(doc, "自动模式仍然可以由 STM32 自主控制灌溉和生长灯，但手机端不提供人工调节入口。这里的“不显示灌溉控制”是为了避免人工命令与自动算法争夺执行器，不是取消自动养护功能。")
    doc.add_heading("7.2 手动模式", level=2)
    add_para(doc, "手动模式用于评委验证远程执行闭环。水泵不是按住多久就开多久，而是一次提交一个有上限的短任务；即使网页断开或 ESP32 重启，STM32 的独立超时也会关闭水泵。")
    doc.add_heading("7.3 氛围模式", level=2)
    add_table(doc, ["索引", "协议名称", "页面名称", "视觉特征"], [
        ("0", "RAINBRTH", "彩虹呼吸流", "彩虹色相流动并叠加呼吸亮度"),
        ("1", "BREATH", "蓝紫呼吸", "蓝紫色缓慢明暗变化"),
        ("2", "WARM", "暖橙呼吸", "偏暖橙色的柔和呼吸"),
        ("3", "DUAL", "双色流动", "两种颜色沿灯带移动"),
    ], [900, 1900, 2300, 4260])
    add_para(doc, "亮度范围为 0~100%。首次实机建议保持 20%~30%。100 颗 WS2812 全亮时电流可能很大，应使用独立 5 V 电源并与控制板共地。")


def add_frontend(doc):
    doc.add_heading("8  手机网页前端从零解释", level=1)
    doc.add_heading("8.1 页面不是存放在互联网服务器", level=2)
    add_para(doc, "index.html 在开发阶段是普通网页文件。update_header.cmd 调用 generate_header.ps1，把整个 HTML 转换成 esp32_page.h 中的 PROGMEM 字符串。编译后，这个字符串和 ESP32 程序一起写入 Flash。手机请求根路径 / 时，ESP32 用 server.send_P 返回该字符串。")
    add_code(doc, '#include "esp32_page.h"\n\nserver.on("/", HTTP_GET, []() {\n  server.send_P(200, "text/html; charset=utf-8", PAGE);\n});')
    add_callout(doc, "所以掉电不会丢页面", "网页属于固件的一部分，普通断电不会擦除；只有重新烧录或擦除 Flash 才会改变。", "green")
    doc.add_heading("8.2 HTML、CSS、JavaScript 各自做什么", level=2)
    add_table(doc, ["技术", "本项目中的作用", "你可以怎样理解"], [
        ("HTML", "定义状态区、传感器区、模式按钮、AI区", "骨架和控件清单"),
        ("CSS", "网格、颜色、按钮状态、390px手机适配", "视觉规则和排版"),
        ("JavaScript", "fetch接口、解析JSON、显示隐藏、错误处理", "页面的控制程序"),
    ], [1400, 4750, 3210])
    doc.add_heading("8.3 为什么不用每次刷新整个网页", level=2)
    add_para(doc, "整页刷新会闪烁、丢失当前操作状态并浪费传输。当前实现只通过 API 取 JSON，再局部更新 DOM。数据和页面结构分离后，STM32/ESP32 只关心字段，前端可以独立重新排版。")
    doc.add_heading("8.4 模式界面如何互斥", level=2)
    add_para(doc, "render() 根据 data.mode 设置 manualPanel.hidden 和 ambientPanel.hidden。自动模式时两者均隐藏；手动模式只取消 manualPanel 的 hidden；氛围模式只取消 ambientPanel 的 hidden。与此同时，disabled 属性阻止不可用按钮被点击，ESP32 后端还会做第二次模式检查。")
    doc.add_heading("8.5 响应式布局是什么", level=2)
    add_para(doc, "同一份 HTML 同时服务电脑和手机。CSS 的 @media 规则在屏幕较窄时把双栏变单栏、四个传感器变成两列，并缩小边距。它不是分别制作两套页面，而是根据视口宽度应用不同布局规则。")
    doc.add_heading("8.6 为什么短期选择 Web 而不是 App/小程序", level=2)
    for text in [
        "免安装，评委连接热点后即可打开；Android、iOS 和电脑均可使用。",
        "ESP32 可直接托管静态页面，无需应用商店签名、审核或小程序平台配置。",
        "HTTP API 与未来 App/小程序可复用。以后更换前端，底层设备协议不必推倒重来。",
        "局限是浏览器后台保活、系统权限和原生通知能力弱于 App，目前也没有公网远程访问。"
    ]:
        add_bullet(doc, text)
    doc.add_heading("8.7 当前 UI 的进阶功能", level=2)
    add_para(doc, "当前页面在不改变通信协议的前提下增加了三类面向演示的反馈。第一类是控制反馈：手动浇水发送后先等待 STM32 的 Token ACK，确认成功后才开始显示倒计时；倒计时结束或收到停止反馈后恢复安全提示。第二类是趋势反馈：网页在内存中保留土壤、温度、光照最近 5 次有效值，用轻量 SVG 折线显示变化，不写入 Flash，也不伪造缺失数据。第三类是 AI 报告反馈：把等级、标题、证据、建议、置信度和来源分开呈现，评委可以看出 AI 的依据，而不是只看到一段不可解释的文字。")
    add_callout(doc, "为什么只保留 5 次", "比赛现场需要的是短期变化提示，不是完整历史数据库。5 个点足以看出上升、下降或稳定趋势，同时不会让 ESP32 网页占用过多内存；以后接入电脑网关数据库后再扩展为小时、天级曲线。", "blue")
    doc.add_heading("8.8 动效的设计边界", level=2)
    add_para(doc, "页面使用短时淡入、数值更新提示和按钮按压反馈，所有动效都对应真实交互事件；没有持续漂浮、炫光或自动循环装饰。这样既让操作更流畅，也不会掩盖传感器数值和设备状态。系统还识别手机的 prefers-reduced-motion 设置，用户关闭动态效果时会降低动画。")


def add_network(doc):
    doc.add_heading("9  双网络、固定入口与联网边界", level=1)
    doc.add_heading("9.1 AP+STA 双模式", level=2)
    add_para(doc, "ESP32 同时维护两个网络身份：AP 侧是固定本地入口，STA 侧用于加入外部局域网。两者服务不同目的，不应混为一条连接。")
    add_table(doc, ["接口", "连接关系", "地址特点", "主要用途"], [
        ("AP", "手机 → PlantDoctor-ESP32", "ESP32固定为192.168.4.1", "稳定打开UI和本地控制"),
        ("STA", "ESP32 → PlantAI", "由热点DHCP动态分配", "访问电脑AI网关"),
    ], [1100, 3000, 3000, 2260])
    doc.add_heading("9.2 推荐比赛组网", level=2)
    steps = [
        "演示手机连接 PlantDoctor-ESP32，始终访问 192.168.4.1。",
        "ESP32 的 STA 接口和比赛电脑同时连接一个独立的 2.4 GHz 热点或路由器 PlantAI。",
        "手机点击 AI 诊断时，请求先到 ESP32；ESP32 再从 STA 接口访问电脑网关，所以手机本身不需要直接接触 API Key。"
    ]
    add_steps(doc, steps)
    doc.add_heading("9.3 为什么手机用 5G 流量时访问不了局域网 IP", level=2)
    add_para(doc, "192.168.x.x 和 192.168.4.1 都是私有局域网地址，不会在公网路由。手机切到蜂窝数据后不再位于 ESP32 所在局域网，自然无法访问。这不是 API Token 失效，而是网络路径不存在。")
    doc.add_heading("9.4 Captive Portal 的作用", level=2)
    add_para(doc, "ESP32 的 DNS 服务器把未知域名解析到 192.168.4.1，并处理 Android、iOS/macOS、Windows 常见的联网检测路径。系统可能自动弹出控制台；若没有弹出，手动输入固定地址即可。")
    add_callout(doc, "能力边界", "当前方案是现场近距离局域网控制，不是跨城市公网远程控制。若要公网访问，需要云服务器、设备鉴权、TLS、消息队列或安全隧道等额外建设。", "amber")


def add_ai(doc):
    doc.add_heading("10  通义千问 AI 诊断链路", level=1)
    doc.add_heading("10.1 为什么增加电脑网关", level=2)
    for text in [
        "API Key 不写入 ESP32 固件和网页，避免被抓包或反编译直接获取。",
        "Node.js 更容易处理 HTTPS、超时、JSON、模型返回格式和错误日志。",
        "云端失败时，网关可返回本地规则诊断，现场演示不至于完全失效。",
        "后续更换模型时主要修改网关，不必频繁烧录 ESP32。"
    ]:
        add_bullet(doc, text)
    doc.add_heading("10.2 自动发现", level=2)
    add_para(doc, "ESP32 在外部局域网通过 UDP 8789 广播 PLANT_AI_DISCOVER_V1。网关回复 PLANT_AI_GATEWAY_V1|8788|cloud_ready。ESP32 记录回复者 IP 和端口，15 秒收不到新回复则判定网关离线。这样无需把电脑动态 IP 写死。")
    doc.add_heading("10.3 一次诊断的内部过程", level=2)
    steps = [
        "网页 POST /api/diagnose，ESP32 先确认网关在线。",
        "ESP32 复制 soil、temp、humidity、lux 快照，立即返回 HTTP 202，状态设为 running。",
        "独立 FreeRTOS 任务向 http://电脑IP:8788/api/diagnose POST JSON，连接超时 4 秒，总超时约 18 秒。",
        "网关先运行确定性本地规则，再调用 qwen-plus，并要求模型只输出规定字段的 JSON。",
        "返回字段包含 level、title、summary、actions、evidence、confidence。网关校验字段和长度后再返回 ESP32。",
        "网页轮询 /api/ai-result，状态 success 后显示报告；若云端失败，source 标为 local_rules 且 degraded=true。"
    ]
    add_steps(doc, steps)
    add_code(doc, '{\n  "level":"warning",\n  "title":"土壤湿度偏低",\n  "summary":"其余环境数据可接受，主要风险来自根区缺水。",\n  "actions":["短时分次补水","5分钟后复测"],\n  "evidence":["土壤湿度35%","温度26°C"],\n  "confidence":91\n}')
    doc.add_heading("10.4 AI 不直接控制执行器", level=2)
    add_para(doc, "模型只输出诊断建议，不生成可直接执行的水泵命令。这样可避免模型幻觉、提示注入或云端异常直接影响物理设备。真正的自动控制仍由 STM32 中可验证的阈值、状态机和超时逻辑完成。")
    doc.add_heading("10.5 API Key 与额度", level=2)
    add_para(doc, "Key 由 PowerShell 以 SecureString 输入，只放在网关进程环境变量中。关闭窗口或电脑重启后需要重新输入。HTTP 401/403 通常是 Key 或权限问题；404 通常是接口路径问题；429 通常是限流或额度问题。曾经公开展示过的 Key 必须禁用并重新生成。")


def add_persistence(doc):
    doc.add_heading("11  掉电保存、默认值与安全边界", level=1)
    add_table(doc, ["内容", "存储位置", "断电结果"], [
        ("ESP32/STM32程序", "芯片Flash", "保留"),
        ("手机网页UI", "ESP32 Flash中的PROGMEM", "保留"),
        ("热点名称与密码", "编译进ESP32固件", "保留"),
        ("当前模式", "运行内存RAM", "复位为自动模式"),
        ("当前灯效", "运行内存RAM", "复位为索引0/彩虹呼吸流"),
        ("亮度", "运行内存RAM", "复位为20%"),
        ("水泵状态", "运行内存和GPIO", "上电保持关闭"),
        ("传感器与网关地址", "运行时缓存", "重新采集/重新发现"),
        ("千问API Key", "电脑网关进程环境变量", "关闭网关后清除"),
    ], [2300, 3500, 3560])
    add_callout(doc, "推荐策略", "比赛系统应保持上电自动模式和水泵关闭。若需要记忆，可只把灯效与亮度写入 NVS；不要自动恢复“正在浇水”。", "red")


def add_file_map(doc):
    doc.add_heading("12  文件地图与修改流程", level=1)
    add_table(doc, ["文件", "作用", "何时修改"], [
        ("index.html", "手机网页唯一设计源", "调整布局、文案、JS交互"),
        ("generate_header.ps1", "把HTML转换为C++头文件", "通常不改"),
        ("update_header.cmd", "一键同步两个esp32_page.h", "每次改网页后运行"),
        ("esp32_page.h", "生成的内嵌网页", "不要手工改"),
        ("esp32_plant_doctor.ino", "Wi-Fi、HTTP、UART、AI转发", "改接口或网络逻辑"),
        ("preview_server.js", "电脑端模拟ESP32接口", "前端联调时使用"),
        ("ai_gateway/ai_gateway.js", "千问调用和规则兜底", "改模型或诊断策略"),
        ("ai_gateway/start_qwen_gateway.ps1", "安全输入Key和端点", "改启动配置"),
        ("STM32 applications/main.c", "串口MSH控制命令", "增加设备命令"),
        ("thread_manager.c", "每秒非阻塞遥测", "增加上报字段"),
        ("plant_control.c", "模式、自动策略、执行安全", "改控制算法"),
    ], [3100, 3600, 2660])
    doc.add_heading("12.1 修改手机页面的正确步骤", level=2)
    steps = [
        "只编辑 esp32_web_console/index.html，并先在 http://127.0.0.1:8766 预览。",
        "运行 update_header.cmd，确认 esp32_plant_doctor/esp32_page.h 已更新。",
        "Arduino IDE 打开 esp32_plant_doctor.ino，选择 ESP32S3 Dev Module。",
        "设置 16MB Flash、OPI PSRAM、Huge APP 3MB、USB CDC Enabled。",
        "编译并上传，然后手机断开重连 PlantDoctor-ESP32，重新打开 192.168.4.1。"
    ]
    add_steps(doc, steps)
    add_callout(doc, "常见错误", "只改 index.html 而没有重新生成 esp32_page.h，浏览器预览会变，但烧录后的 ESP32 页面不会变。", "amber")


def add_demo_sop(doc):
    doc.add_heading("13  国赛现场演示 SOP", level=1)
    doc.add_heading("13.1 赛前准备", level=2)
    for text in [
        "准备独立 2.4 GHz 热点/路由器，SSID 为 PlantAI；确认电脑和 ESP32 STA 都能加入。",
        "启动千问网关，输入新 API Key，确认窗口显示 cloud ready，并访问 http://127.0.0.1:8788/health。",
        "STM32、ESP32 和灯带电源共地；大灯带使用独立 5 V 电源。",
        "手机清除旧 Wi-Fi 自动切换干扰，连接 PlantDoctor-ESP32；关闭“自动切换到移动数据”。",
        "打开 192.168.4.1，先做串口往返测试，再检查四项传感器数据。",
        "准备离线兜底话术和一张固定入口二维码卡。"
    ]:
        add_bullet(doc, text)
    doc.add_heading("13.2 推荐演示顺序（约 3 分钟）", level=2)
    sequence = [
        "展示手机无需安装 App，通过固定热点和固定网址进入控制台。",
        "触碰或改变传感器环境，说明 STM32 每秒上报、网页每 2 秒刷新。",
        "点击通信测试，展示 Token 对应的往返 ACK，证明不是静态演示页面。",
        "切换手动模式，页面只出现灌溉控制；执行 3 秒浇水并展示自动停止。",
        "切换氛围模式，页面只出现灯效与亮度；演示两种灯效和 20%~30%亮度。",
        "回到自动模式，强调手动和氛围控制均消失，执行器控制权回归自动算法。",
        "点击 AI 深度诊断，指出证据、建议、置信度和来源；说明云端异常时的本地兜底。",
        "最后用一句话总结：可靠控制在 STM32，连接与交互在 ESP32，复杂解释交给 AI。"
    ]
    add_steps(doc, sequence)
    doc.add_heading("13.3 演示时不要做", level=2)
    for text in [
        "不要把 API Key 投屏、写进代码或截图。",
        "不要在自动模式下声称手机可以手动开泵；当前设计故意禁止。",
        "不要把网页说成已经发布的 App 或微信小程序。",
        "不要把局域网访问说成全球远程控制。",
        "不要把 AI 建议说成 AI 直接控制水泵。",
        "不要把 100 颗灯带在 USB 供电下长时间开到 100%。"
    ]:
        add_bullet(doc, text)


def add_troubleshooting(doc):
    doc.add_heading("14  常见故障定位", level=1)
    add_table(doc, ["现象", "优先判断", "处理方法"], [
        ("看不到PlantDoctor热点", "ESP32未启动或供电/固件异常", "看串口启动日志，确认AP started"),
        ("连热点但页面打不开", "地址或手机网络切换", "手输192.168.4.1，关闭移动数据自动切换"),
        ("页面有但STM32离线", "UART接线/波特率/共地", "TX交叉、GPIO17/18、115200、检查@DATA"),
        ("数据一直--", "STM32未输出字段或传感器异常", "看@DATA是否含TEMP/HUMI/LUX及ERROR"),
        ("按钮指令超时", "ACK未返回或Token不匹配", "串口看esp_*命令和@ACK"),
        ("自动模式不能开泵", "这是模式隔离的预期行为", "切换手动模式后操作"),
        ("不能调灯效", "当前不是氛围模式", "切换氛围模式"),
        ("等待发现电脑网关", "ESP32与电脑不在同一外部局域网", "连接同一PlantAI，放行UDP8789/HTTP8788"),
        ("cloud HTTP 404", "API路径不存在", "使用/compatible-mode/v1/chat/completions"),
        ("cloud HTTP 401/403", "Key或业务空间权限", "新建/校验Key和对应工作空间"),
        ("cloud HTTP 429", "限流或额度", "等待、检查额度，使用本地规则兜底"),
        ("AI很慢但页面正常", "云请求正在异步执行", "等待18秒内结果，检查电脑网关日志"),
        ("断电后灯效复位", "当前设置未写NVS", "属当前设计，默认20%彩虹呼吸"),
    ], [2450, 3100, 3810])
    add_callout(doc, "定位顺序", "先分清是哪一段断了：传感器→STM32、STM32→ESP32、手机→ESP32、ESP32→电脑、电脑→千问。不要一看到页面异常就把问题归因于 Token。", "blue")


QA = [
    ("为什么选择网页，而不是直接开发 App 或微信小程序？", "网页免安装、跨平台、ESP32可直接托管，最适合短期国赛交付。", "底层已抽象成 HTTP API，未来 App 或小程序仍可复用 /api/status、/api/control 和 /api/diagnose。当前取舍优先保证现场稳定和开发周期，而不是否定原生应用。"),
    ("你们这个到底是不是 App？", "当前是手机浏览器 Web 控制台，不是原生 App。", "它具备接近 App 的移动端交互，但没有安装包、应用商店发布和原生权限。准确表述能体现我们清楚技术边界。"),
    ("网页为什么断电后还在？", "HTML被转成PROGMEM并随ESP32固件写入Flash。", "手机访问根路径时由ESP32直接返回网页，不依赖互联网服务器。普通断电只清RAM，不会擦除Flash。"),
    ("每次上电网址会改变吗？", "固定热点入口始终是192.168.4.1。", "STA侧连接外部热点获得的地址可能变化，但比赛主入口走ESP32 AP，所以不依赖动态IP；Captive Portal还能引导打开页面。"),
    ("为什么手机用5G流量访问不了？", "因为192.168.x.x是局域网私有地址，蜂窝网络没有到ESP32的路由。", "这与API额度无关。要跨公网需增加云端设备接入、鉴权、TLS和消息转发，目前系统定位为现场局域网控制。"),
    ("没有互联网时还能用吗？", "本地页面、传感器查看、模式切换和控制都能用。", "通义千问云诊断需要外网；网关在线但云端失败时可返回本地规则。若电脑网关也不在线，页面仍有基础阈值诊断。"),
    ("为什么ESP32要同时开AP和STA？", "AP提供固定手机入口，STA连接外部局域网寻找电脑AI网关。", "两条网络职责分离，使UI不受热点DHCP地址变化影响，同时保留云端能力。"),
    ("为什么还需要电脑，ESP32不能直接调用千问吗？", "电脑用于隔离API Key并处理复杂HTTPS和兜底逻辑。", "ESP32直连技术上可行，但Key会进入固件，更新模型和排错也更困难。比赛电脑网关提高安全性、可维护性和演示可观测性。"),
    ("API Key存在哪里？", "只存在电脑网关进程的环境变量中。", "网页和固件都不包含Key；关闭网关后Key清除。曾经暴露的Key必须立即禁用并重新生成。"),
    ("如何自动找到电脑网关？", "ESP32用UDP广播发现，网关回复自己的HTTP端口和状态。", "发现端口8789，回复包含8788和cloud_ready/local_fallback。15秒无心跳则判离线，避免继续请求失效地址。"),
    ("为什么状态使用HTTP轮询，不用WebSocket？", "2秒级环境监测对实时性要求不高，轮询实现简单且稳定。", "WebSocket能降低延迟和重复请求，适合更高频数据；当前传感器每秒遥测，HTTP轮询足够且更易调试。"),
    ("为什么不用MQTT？", "现场单设备、局域网直连场景下HTTP链路更短。", "MQTT适合多设备、云端消息总线和离线队列。如果扩展温室集群，我们会引入设备身份、MQTT Broker和主题权限。"),
    ("STM32和ESP32之间为什么用UART？", "UART简单、成熟、调试直观，带宽满足每秒遥测和低频控制。", "115200波特率远高于当前报文量；文本协议便于串口观察。量产可进一步增加长度、CRC和序列号。"),
    ("如何证明网页不是假数据？", "传感器变化会经STM32实时上报，通信测试还有Token闭环ACK。", "网页只显示 /api/status 返回的数据；无效字段显示--或ERROR。现场可遮光、改变土壤探头或温湿度，并同步观察STM32串口。"),
    ("串口打印会不会阻塞控制？", "遥测运行在最低优先级线程，只读取缓存，每秒输出一行。", "传感器采样和控制线程独立运行，遥测不等待DHT或BH1750完成转换；115200下一行报文传输时间也很短。"),
    ("控制命令丢了怎么办？", "页面必须等匹配Token的ACK才显示执行成功。", "6秒内没有匹配应答就提示超时。当前没有自动重发，避免重复执行物理动作；用户可确认状态后重新操作。"),
    ("Token和API Token是同一个东西吗？", "不是。控制Token只是一次命令的临时流水号。", "它用于把UART ACK和网页请求对应；千问API Key用于云端认证，两者作用和安全级别完全不同。"),
    ("为什么自动模式不能显示手动灌溉按钮？", "为了避免人工命令与自动算法争夺水泵。", "自动模式仍由STM32自主灌溉；手机只是没有人工入口。切换手动模式会先关闭水泵，再移交短时控制权。"),
    ("为什么氛围模式不能灌溉？", "该模式的执行器职责被限定为灯效，水泵必须关闭。", "模式隔离让状态可解释，也减少竞态。网页隐藏、ESP32接口校验和STM32执行逻辑共同保证。"),
    ("如何防止水泵失控？", "STM32强制单次最多5秒，切换模式立即停泵。", "即使网页断开或ESP32卡住，STM32控制线程仍独立计时。ESP32还会限制参数范围，非手动模式拒绝pump_on。"),
    ("AI会不会直接把植物浇坏？", "不会，AI只生成建议，不直接控制执行器。", "物理执行由STM32确定性策略和人工模式命令完成。这样把大模型用于解释与辅助决策，而不是未经验证的闭环控制。"),
    ("如何降低AI幻觉？", "只给实时传感器数据，要求固定JSON字段，并用本地规则作为基线。", "网关限制字符串长度、等级枚举和数组数量，提示模型不得虚构病害与品种。最终建议仍不直接执行。"),
    ("AI诊断为什么不会卡住网页？", "ESP32把云请求放在独立FreeRTOS任务中。", "启动接口立即返回202，网页轮询结果；主loop继续处理UART、DNS、Wi-Fi和HTTP。互斥锁保护诊断状态和结果。"),
    ("云端失败时系统怎么降级？", "网关返回local_rules并标记degraded=true。", "本地规则根据土壤、温度、湿度、光照给出基础判断；页面显示来源，避免把规则结果冒充云模型。"),
    ("HTTP 404、401、429分别说明什么？", "404是路径，401/403是认证权限，429是限流或额度。", "网络能到服务器但路径不存在会404；Key错误或工作空间不匹配会401/403；请求过快或额度不足可能429。应根据状态码定位而不是盲目换网络。"),
    ("传感器坏了，AI会怎么处理？", "无效值使用null或ERROR，不伪造数据。", "网关只分析可用字段，并降低证据数量和置信度。页面明确显示不可用，便于评委看到故障感知能力。"),
    ("掉电后会恢复上次模式吗？", "不会，当前安全默认是自动模式、水泵关闭、灯效0、亮度20%。", "程序和网页在Flash中保留，运行状态在RAM中复位。可用NVS记忆灯效和亮度，但不建议恢复正在浇水。"),
    ("这个系统的实时性如何？", "硬件控制实时性由STM32线程保证，手机显示是秒级。", "STM32控制不等待网页；遥测1秒一次、网页2秒一次。AI是十秒级辅助诊断，不参与毫秒级执行。"),
    ("为什么由STM32做主控，不全部放到ESP32？", "保留成熟的传感器和执行器实时控制，ESP32专注通信。", "职责分离降低改动风险；网络或AI异常不影响本地自动养护，也便于说明系统的安全边界。"),
    ("当前方案还有哪些不足？", "没有公网远程访问、持久化历史曲线和设备级强鉴权。", "比赛阶段优先完成稳定闭环。后续可增加NVS设置、时序数据库、用户鉴权、TLS、MQTT、多设备管理和小程序/原生App。"),
    ("这部分如何体现AI主题，而不是只调用接口？", "AI读取真实多模态环境数据链路中的结构化传感器信息，并提供证据化诊断。", "系统包含模型输入约束、JSON结构化输出、规则基线、降级标记、密钥隔离和物理执行边界，体现的是可落地的边缘AI工程，而不只是聊天窗口。"),
    ("如果要扩展到多个花盆，架构怎么改？", "给每台设备唯一ID并把状态发布到统一消息服务。", "可由MQTT管理主题，网关按device_id存储历史，前端增加设备列表；STM32与ESP32本地安全闭环仍可复用。"),
    ("为什么不把所有状态都掉电保存？", "并非所有状态都适合恢复，尤其是执行器运行状态。", "配置和动作要分开：灯效偏好可保存，水泵运行必须上电清零；模式是否保存也应通过风险评估决定。"),
    ("评委手机能直接看到吗？", "可以，连接PlantDoctor-ESP32并访问192.168.4.1即可。", "不需要安装应用，也不需要评委手机拥有互联网。AI请求由ESP32通过另一网络接口转给电脑网关。"),
    ("为什么要在网页上显示最近5次趋势？", "让评委看到数据是持续变化的，而不是静态数字。", "网页只在RAM中保留最近5次有效采样，并用轻量SVG折线显示。它不改变STM32采样周期，也不把临时历史误认为掉电保存数据；要做长期趋势时再交给电脑网关或数据库。"),
    ("水泵倒计时从什么时候开始？", "收到STM32匹配Token的ACK后开始。", "按钮点击只代表网页发起请求，ESP32和STM32都要校验；只有ACK确认执行成功，页面才显示剩余秒数。若没有ACK，页面显示超时，不会假装水泵已经运行。"),
    ("为什么AI报告要显示证据和来源？", "让模型结论可解释，并区分云端报告和本地兜底。", "报告把level、title、summary、actions、evidence、confidence拆成字段。评委可以从证据回到真实传感器数据，也能知道云端不可用时系统是否进入local_rules降级。"),
]


def add_qa(doc):
    doc.add_page_break()
    doc.add_heading("15  评委高频问题与参考回答", level=1)
    add_callout(doc, "练习方法", "先背每题的“推荐短答”，再理解“技术展开”。答辩先用一句话给结论，评委继续追问时再展开，不要一开始堆术语。", "green")
    for index, (question, short, detail) in enumerate(QA, 1):
        doc.add_heading(f"Q{index}  {question}", level=3)
        add_para(doc, f"推荐短答：{short}", bold_lead="推荐短答：")
        add_para(doc, f"技术展开：{detail}", bold_lead="技术展开：", color=MUTED)


def add_speaking_templates(doc):
    doc.add_page_break()
    doc.add_heading("16  可直接练习的答辩表达", level=1)
    doc.add_heading("16.1 30 秒总述", level=2)
    add_callout(doc, "示例", "我们保留 STM32 作为可靠控制核心，增加 ESP32-S3 作为联网协处理器。STM32 每秒通过 UART 上报土壤、温湿度、光照和模式状态，ESP32 在固定热点上提供手机 Web 控制台，并把手机操作转成带 Token 的串口命令。AI 部分通过电脑网关安全调用通义千问，Key 不进入固件；云端失效时保留本地规则。三个模式严格隔离，水泵最长 5 秒，AI 只给建议不直接控制执行器。", "blue")
    doc.add_heading("16.2 解释一条控制命令", level=2)
    add_callout(doc, "示例", "评委点击浇水后，网页并不会直接拉高 GPIO。它先 POST 到 ESP32，ESP32 检查当前是否手动模式，再生成 Token，通过 UART 发送给 STM32。STM32 再次检查模式并启动有 5 秒上限的任务，最后返回同 Token 的 ACK。网页匹配到 ACK 后才提示成功，所以这是一个有确认、有超时、有安全边界的闭环。", "green")
    doc.add_heading("16.3 解释 AI 的价值", level=2)
    add_callout(doc, "示例", "传统阈值可以判断某一个指标是否异常，但不擅长把土壤、温度、湿度和光照组合成评委容易理解的建议。我们让千问做综合解释，同时保留规则基线和来源标记。AI 不控制水泵，只输出结构化诊断，执行仍由 STM32 的确定性逻辑负责。", "amber")
    doc.add_heading("16.4 被问到不足时", level=2)
    add_callout(doc, "示例", "当前版本定位于比赛现场局域网，优势是固定入口、免安装和断网可控；不足是没有公网远程访问、历史数据库和用户级鉴权。下一步会在不改变 STM32 安全闭环的前提下增加设备身份、MQTT/云端历史数据和小程序外壳。", "gray")


def add_appendix(doc):
    doc.add_heading("17  术语速查与接口附录", level=1)
    doc.add_heading("17.1 术语速查", level=2)
    add_table(doc, ["术语", "一句话解释"], [
        ("PROGMEM", "把网页常量放入ESP32程序Flash，而不是长期占用RAM"),
        ("NVS", "ESP32非易失键值存储，可保存少量配置"),
        ("Captive Portal", "连接热点后把系统联网检测引导到本地页面"),
        ("DHCP", "热点给设备自动分配IP地址"),
        ("RSSI", "Wi-Fi接收信号强度，越接近0通常越强"),
        ("CORS", "浏览器跨来源请求限制；网关已返回允许头"),
        ("FreeRTOS任务", "ESP32上的并发任务，AI请求在独立任务执行"),
        ("降级", "云端不可用时转为能力较弱但可用的本地规则"),
        ("幂等/重放风险", "相同物理命令重复发送可能重复执行，因此当前超时不自动重发"),
    ], [2200, 7160])
    doc.add_heading("17.2 HTTP 接口", level=2)
    add_table(doc, ["方法与路径", "调用者", "用途/返回"], [
        ("GET /", "手机浏览器", "返回Flash中的完整网页"),
        ("GET /api/status", "网页每2秒", "传感器、模式、在线、ACK和网关状态"),
        ("POST /api/control", "网页按钮", "模式、泵、灯效、亮度、PING"),
        ("POST /api/diagnose", "网页AI按钮", "ESP32启动异步AI任务，返回202"),
        ("GET /api/ai-result", "网页轮询", "idle/running/success/error及报告"),
        ("GET /health", "浏览器/调试", "电脑网关是否cloud_ready"),
        ("POST 网关/api/diagnose", "ESP32", "传感器快照换取结构化诊断"),
    ], [2600, 2000, 4760])
    doc.add_heading("17.3 串口报文", level=2)
    add_code(doc, "# 遥测\n@DATA,ADC=1409,SOIL=35,TEMP=26,HUMI=61,LUX=820,MODE=AUTO,EFFECT=RAINBRTH,LED=20\n\n# 控制\nesp_mode manual 12345\nesp_pump on 3000 12346\nesp_ambient set 2 12347\nesp_light brightness 30 12348\n\n# 应答\n@ACK,MODE,MANUAL,12345\n@ACK,PUMP,ON,12346\n@ERR,PUMP,MANUAL_REQUIRED,12349")
    doc.add_heading("17.4 最终自检清单", level=2)
    for text in [
        "能用自己的话画出 STM32→ESP32→手机 和 ESP32→电脑→千问 两条路径。",
        "能解释 AP 与 STA 的区别，以及固定 192.168.4.1 为什么不变。",
        "能说明 GET、POST、JSON、UART、ACK、Token 各自含义。",
        "能说明自动、手动、氛围模式分别允许哪些操作。",
        "能说明本地控制不依赖互联网，但AI云诊断需要外部网络和电脑网关。",
        "能说明网页/程序在Flash，当前模式/灯效/亮度在RAM。",
        "能说明AI不直接控制执行器，水泵最长5秒。",
        "能根据404、401/403、429和等待网关判断故障层级。",
        "能完整演示实时数据、PING、三模式、AI报告和离线兜底。"
    ]:
        add_bullet(doc, text)
    add_callout(doc, "最后一句", "这套扩展的竞争力不只在界面，而在于把手机交互、边缘联网、实时控制和大模型诊断组合成了可解释、可降级、可安全演示的完整系统。", "green")


def main():
    create_diagrams()
    doc = setup_document()
    add_cover(doc)
    add_navigation(doc)
    add_project_overview(doc)
    add_basics(doc)
    add_architecture(doc)
    add_boot_flow(doc)
    add_data_flow(doc)
    add_control_flow(doc)
    add_modes(doc)
    add_frontend(doc)
    add_network(doc)
    add_ai(doc)
    add_persistence(doc)
    add_file_map(doc)
    add_demo_sop(doc)
    add_troubleshooting(doc)
    add_qa(doc)
    add_speaking_templates(doc)
    add_appendix(doc)

    props = doc.core_properties
    props.title = "AI植物医生 ESP32手机端与AI扩展功能详解及答辩问答"
    props.subject = "国赛扩展功能技术手册"
    props.author = "AI Plant Doctor 项目组"
    props.keywords = "ESP32-S3, STM32, RT-Thread, 手机网页, 通义千问, 答辩"
    props.comments = "基于当前工程代码生成"
    doc.save(OUTPUT)
    print(OUTPUT)


if __name__ == "__main__":
    main()
