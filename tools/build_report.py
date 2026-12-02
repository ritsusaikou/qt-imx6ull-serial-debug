# -*- coding: utf-8 -*-
"""生成《串口/网络调试助手》课程设计报告 DOCX。

- 第 1 页使用已有封面（docs/课程设计_论文封面.docx），题目改为“串口/网络调试助手”
- 正文样式参照 docs/本科毕业论文参考模板（人文社科）（信息专业适用）.docx：
  正文 宋体小四、固定行距 20 磅、首行缩进 2 字符；
  一级标题 黑体三号加粗居中，二级 黑体 15 磅，三级 黑体 14 磅
- 结构参考 docs/课程报告_基于frp的嵌入式开发板网络服务器.docx
"""
import os
import re

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.style import WD_STYLE_TYPE
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK, WD_LINE_SPACING, WD_TAB_ALIGNMENT, WD_TAB_LEADER
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COVER = os.path.join(ROOT, "docs", "课程设计_论文封面.docx")
OUT = os.path.join(ROOT, "docs", "课程设计报告_串口网络调试助手.docx")
SHOT = os.path.join(ROOT, "docs", "screens")

doc = Document(COVER)

# ---------------------------------------------------------------- 封面：成员 / 班级 / 学号
COVER_NAMES = ["吴庭轩", "胡峻玮", "俞柯名"]
COVER_IDS = ["19224110", "19224121", "19224122"]
COVER_CLASS = ["计科", "241"]

_FIELDS = {
    "姓名": COVER_NAMES,
    "学号": COVER_IDS,
    "班级": COVER_CLASS,
}

for _par in doc.paragraphs:
    _key = _par.text.replace(" ", "").replace("\u3000", "")
    _name = next((k for k in _FIELDS if _key.startswith(k + "：")), None)
    if not _name:
        continue

    # 找到标签 run（以“：”结尾），其后的 run 承载填写内容
    _label = None
    for _i, _r in enumerate(_par.runs):
        if _r.text.strip().endswith("："):
            _label = _i
    if _label is None:
        continue

    _value_runs = _par.runs[_label + 1:]
    _first = next((r for r in _value_runs if r.text.strip()), None)
    if _first is None:
        continue

    # 保留原有制表符/空格前缀（封面靠 tab 对齐），只重写填写内容
    _prefix = "".join(r.text for r in _value_runs)
    _prefix = _prefix[:len(_prefix) - len(_prefix.lstrip(" \t\u3000"))]
    _sep = " " if _name == "班级" else "  "
    _first.text = _prefix + _sep.join(_FIELDS[_name])
    for _r in _value_runs:
        if _r is not _first:
            _r.text = ""

# ---------------------------------------------------------------- 封面题目
for par in doc.paragraphs:
    for run in par.runs:
        if "网络调试助手" in run.text:
            run.text = run.text.replace("网络调试助手", "串口/网络调试助手")

# ---------------------------------------------------------------- 样式
def east_asia(style, name):
    rpr = style.element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.insert(0, rfonts)
    rfonts.set(qn("w:eastAsia"), name)
    rfonts.set(qn("w:ascii"), "Times New Roman")
    rfonts.set(qn("w:hAnsi"), "Times New Roman")


def outline(style, lvl):
    ppr = style.element.get_or_add_pPr()
    for old in ppr.findall(qn("w:outlineLvl")):
        ppr.remove(old)
    el = OxmlElement("w:outlineLvl")
    el.set(qn("w:val"), str(lvl))
    ppr.append(el)


def get_or_add_style(name):
    try:
        return doc.styles[name]
    except KeyError:
        st = doc.styles.add_style(name, WD_STYLE_TYPE.PARAGRAPH)
        st.base_style = doc.styles["Normal"]
        return st


body_st = get_or_add_style("报告正文")
east_asia(body_st, "宋体")
body_st.font.size = Pt(12)
body_st.font.color.rgb = RGBColor(0, 0, 0)
body_st.paragraph_format.line_spacing_rule = WD_LINE_SPACING.EXACTLY
body_st.paragraph_format.line_spacing = Pt(20)
body_st.paragraph_format.first_line_indent = Cm(0.85)
body_st.paragraph_format.space_before = Pt(0)
body_st.paragraph_format.space_after = Pt(0)
body_st.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY

h1 = get_or_add_style("Heading 1")
east_asia(h1, "黑体")
h1.font.size = Pt(16)
h1.font.bold = True
h1.font.color.rgb = RGBColor(0, 0, 0)
h1.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
h1.paragraph_format.first_line_indent = Cm(0)
h1.paragraph_format.space_before = Pt(24)
h1.paragraph_format.space_after = Pt(18)
h1.paragraph_format.keep_with_next = True
outline(h1, 0)

h2 = get_or_add_style("标题2")
east_asia(h2, "黑体")
h2.font.size = Pt(15)
h2.font.bold = False
h2.font.color.rgb = RGBColor(0, 0, 0)
h2.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT
h2.paragraph_format.first_line_indent = Cm(0)
h2.paragraph_format.space_before = Pt(10)
h2.paragraph_format.space_after = Pt(6)
h2.paragraph_format.keep_with_next = True
outline(h2, 1)

h3 = get_or_add_style("标题3")
east_asia(h3, "黑体")
h3.font.size = Pt(14)
h3.font.bold = False
h3.font.color.rgb = RGBColor(0, 0, 0)
h3.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT
h3.paragraph_format.first_line_indent = Cm(0)
h3.paragraph_format.space_before = Pt(8)
h3.paragraph_format.space_after = Pt(4)
h3.paragraph_format.keep_with_next = True
outline(h3, 2)

cap_st = get_or_add_style("图表题")
east_asia(cap_st, "宋体")
cap_st.font.size = Pt(10.5)
cap_st.font.bold = True
cap_st.font.color.rgb = RGBColor(0, 0, 0)
cap_st.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
cap_st.paragraph_format.first_line_indent = Cm(0)
cap_st.paragraph_format.space_before = Pt(6)
cap_st.paragraph_format.space_after = Pt(6)
cap_st.paragraph_format.line_spacing_rule = WD_LINE_SPACING.SINGLE

tbl_st = get_or_add_style("表格文字")
east_asia(tbl_st, "宋体")
tbl_st.font.size = Pt(10.5)
tbl_st.font.color.rgb = RGBColor(0, 0, 0)
tbl_st.paragraph_format.first_line_indent = Cm(0)
tbl_st.paragraph_format.space_before = Pt(1)
tbl_st.paragraph_format.space_after = Pt(1)
tbl_st.paragraph_format.line_spacing_rule = WD_LINE_SPACING.SINGLE
tbl_st.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER

code_st = get_or_add_style("代码块")
east_asia(code_st, "宋体")
code_st.font.size = Pt(9.5)
code_st.font.name = "Consolas"
code_st.font.color.rgb = RGBColor(0, 0, 0)
code_st.paragraph_format.first_line_indent = Cm(0)
code_st.paragraph_format.left_indent = Cm(0.6)
code_st.paragraph_format.space_before = Pt(2)
code_st.paragraph_format.space_after = Pt(2)
code_st.paragraph_format.line_spacing_rule = WD_LINE_SPACING.SINGLE
code_st.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT

# 目录样式：单倍行距、右对齐点线制表位
for lvl, name in enumerate(("toc 1", "toc 2", "toc 3")):
    if name in [x.name for x in doc.styles]:
        tst = doc.styles[name]
    else:
        tst = doc.styles.add_style(name, WD_STYLE_TYPE.PARAGRAPH)
        tst.base_style = doc.styles["Normal"]
    east_asia(tst, "宋体")
    tst.font.size = Pt(10.5)
    tst.font.color.rgb = RGBColor(0, 0, 0)
    tst.paragraph_format.first_line_indent = Cm(0)
    tst.paragraph_format.left_indent = Cm(0.74 * lvl)
    tst.paragraph_format.line_spacing_rule = WD_LINE_SPACING.SINGLE
    tst.paragraph_format.space_before = Pt(3)
    tst.paragraph_format.space_after = Pt(3)
    tst.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT, WD_TAB_LEADER.DOTS)

# ---------------------------------------------------------------- 第二节（正文）
sec = doc.add_section(WD_SECTION.NEW_PAGE)
sec.page_width = Cm(21.0)
sec.page_height = Cm(29.7)
sec.left_margin = Cm(2.0)
sec.right_margin = Cm(2.0)
sec.top_margin = Cm(2.0)
sec.bottom_margin = Cm(2.0)
sec.header_distance = Cm(1.5)
sec.footer_distance = Cm(1.5)

pg = OxmlElement("w:pgNumType")
pg.set(qn("w:start"), "1")
sec._sectPr.append(pg)

# 页脚页码
sec.footer.is_linked_to_previous = False
fp = sec.footer.paragraphs[0]
fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = fp.add_run()
b = OxmlElement("w:fldChar"); b.set(qn("w:fldCharType"), "begin")
i = OxmlElement("w:instrText"); i.set(qn("xml:space"), "preserve"); i.text = " PAGE "
s = OxmlElement("w:fldChar"); s.set(qn("w:fldCharType"), "separate")
t = OxmlElement("w:t"); t.text = "1"
e = OxmlElement("w:fldChar"); e.set(qn("w:fldCharType"), "end")
for el in (b, i, s, t, e):
    run._r.append(el)

# 打开时自动更新域（目录、页码）
settings = doc.settings.element
uf = OxmlElement("w:updateFields")
uf.set(qn("w:val"), "true")
settings.append(uf)

# ---------------------------------------------------------------- 工具函数
CITE_RE = re.compile(r"\[\[([0-9]+(?:[-,][0-9]+)*)\]\]")


def P(text):
    """正文段落；[[1]]、[[1-2]] 这类标记渲染为上标引用。"""
    p = doc.add_paragraph(style="报告正文")
    pos = 0
    for m in CITE_RE.finditer(text):
        if m.start() > pos:
            p.add_run(text[pos:m.start()])
        r = p.add_run("[" + m.group(1) + "]")
        r.font.superscript = True
        pos = m.end()
    if pos < len(text):
        p.add_run(text[pos:])
    return p


def H1(text, newpage=False):
    if newpage:
        PB()
    p = doc.add_paragraph(style="Heading 1")
    p.add_run(text)
    return p


def H2(text):
    p = doc.add_paragraph(style="标题2")
    p.add_run(text)
    return p


def H3(text):
    p = doc.add_paragraph(style="标题3")
    p.add_run(text)
    return p


def PB():
    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(0)
    p.paragraph_format.space_after = Pt(0)
    p.add_run().add_break(WD_BREAK.PAGE)


def CAP(text):
    p = doc.add_paragraph(style="图表题")
    p.paragraph_format.keep_with_next = True
    p.add_run(text)


def FIG(path, caption, width_cm):
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.first_line_indent = Cm(0)
    p.paragraph_format.space_before = Pt(6)
    p.paragraph_format.space_after = Pt(2)
    p.paragraph_format.keep_with_next = True
    p.add_run().add_picture(path, width=Cm(width_cm))
    CAP(caption)


def shade(cell, color="F2F2F2"):
    tcpr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), color)
    tcpr.append(shd)


def TABLE(caption, headers, rows, widths, first_col_center=True):
    CAP(caption)
    t = doc.add_table(rows=len(rows) + 1, cols=len(headers))
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = False
    try:
        t.style = doc.styles["Table Grid"]
    except KeyError:
        pass
    tblPr = t._tbl.tblPr
    borders = OxmlElement("w:tblBorders")
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        el = OxmlElement("w:" + edge)
        el.set(qn("w:val"), "single")
        el.set(qn("w:sz"), "6")
        el.set(qn("w:space"), "0")
        el.set(qn("w:color"), "000000")
        borders.append(el)
    tblPr.append(borders)

    for j, h in enumerate(headers):
        c = t.cell(0, j)
        c.width = Cm(widths[j])
        shade(c)
        p = c.paragraphs[0]
        p.style = doc.styles["表格文字"]
        r = p.add_run(h)
        r.bold = True
    for i2, row in enumerate(rows):
        for j, val in enumerate(row):
            c = t.cell(i2 + 1, j)
            c.width = Cm(widths[j])
            p = c.paragraphs[0]
            p.style = doc.styles["表格文字"]
            if j > 0:
                p.alignment = WD_ALIGN_PARAGRAPH.LEFT
            p.add_run(str(val))
    # 行不跨页，并尽量让整张表留在同一页
    rows_all = t.rows
    for idx, row in enumerate(rows_all):
        trPr = row._tr.get_or_add_trPr()
        cant = OxmlElement("w:cantSplit")
        trPr.append(cant)
        if idx < len(rows_all) - 1:
            for cell in row.cells:
                for para in cell.paragraphs:
                    para.paragraph_format.keep_with_next = True
    return t


def CODE(lines):
    for ln in lines:
        p = doc.add_paragraph(style="代码块")
        p.add_run(ln)


# ---------------------------------------------------------------- 摘要
H1("摘  要")
P("针对嵌入式开发中串口调试与网络调试工具分离、且只能观察数据而不能直接操作目标板外设的问题，"
  "本文设计并实现了一款基于 Qt 的串口/网络集成调试助手。上位机以 Transport 抽象统一串口、TCP 客户端、"
  "TCP 服务端、UDP 与 SSH 五类通道，复用同一套日志、发送与统计逻辑；板端以 Python 代理接收 ASCII 行指令，"
  "操作 sys-led 与蜂鸣器并主动上报按键与触摸事件，也可通过常驻 SSH 会话直接执行 shell 命令。"
  "针对串口里夹杂 ANSI 颜色控制符的问题，日志视图实现了 SGR 解析与跨包转义续接；针对 U-Boot 与 Linux "
  "命令体系不同，工具从串口输出识别调试阶段并据此切换快捷指令；针对板端代理与 shell 共用串口的冲突，"
  "实现了通道分流、EXIT 退出与后台启动；针对非交互 SSH 无法保持目录的问题，改为常驻 PTY 会话并提供"
  "命令模式与终端模式两种输出形态。同一份源码分别编译为 Windows x64 版与 Linux/ARMv7（armhf）版，"
  "后者运行在 i.MX6ULL 开发板上（glibc 2.23、Qt 5.12.9），"
  "测试表明串口、TCP 与 SSH 三条链路均能稳定完成外设控制与事件回传，达到课程设计目标。")
P("关键词：Qt；串口通信；网络调试；i.MX6ULL；嵌入式系统")

PB()

# ---------------------------------------------------------------- 目录
_tp = doc.add_paragraph()
_tp.alignment = WD_ALIGN_PARAGRAPH.CENTER
_tp.paragraph_format.first_line_indent = Cm(0)
_tp.paragraph_format.space_before = Pt(24)
_tp.paragraph_format.space_after = Pt(18)
_tr = _tp.add_run("目  录")
_tr.font.size = Pt(16)
_tr.font.bold = True
_tr.font.name = "黑体"
_tr._element.get_or_add_rPr()
_rtf = OxmlElement("w:rFonts")
_rtf.set(qn("w:eastAsia"), "黑体")
_tr._element.get_or_add_rPr().insert(0, _rtf)
toc_p = doc.add_paragraph()
toc_p.paragraph_format.first_line_indent = Cm(0)
r1 = toc_p.add_run()
fbegin = OxmlElement("w:fldChar"); fbegin.set(qn("w:fldCharType"), "begin")
instr = OxmlElement("w:instrText"); instr.set(qn("xml:space"), "preserve")
instr.text = ' TOC \\o "1-3" \\h \\z \\u '
fsep = OxmlElement("w:fldChar"); fsep.set(qn("w:fldCharType"), "separate")
tt = OxmlElement("w:t"); tt.text = "（在 Word 中按 Ctrl+A 后 F9 可更新目录）"
fend = OxmlElement("w:fldChar"); fend.set(qn("w:fldCharType"), "end")
for el in (fbegin, instr, fsep, tt, fend):
    r1._r.append(el)

PB()

# ---------------------------------------------------------------- 第一章
H1("第一章 绪论")
H2("1.1 项目背景")
P("嵌入式系统的调试高度依赖“看数据”：内核启动日志、驱动打印、应用输出都从串口出来；而涉及网络功能时，"
  "又需要另一个网络调试助手去收发 TCP/UDP 报文。两个工具来回切换，日志分散在不同窗口，定位一个问题往往"
  "要在串口助手、网络助手和终端之间反复对照。")
P("更麻烦的是，这类助手大多只能“看”，不能“动”。想确认 LED 驱动是否正常、蜂鸣器会不会响，还得另开一个"
  "终端，手工往 /sys/class/leds 里写值，或者编译一个测试程序。调试动作与观察窗口分离，效率很低。")
P("本课程设计使用的开发板为正点原子 i.MX6ULL（Cortex-A7，主频 528 MHz，Linux 4.1.15，Qt 5.12.9，"
  "1024×600 显示屏并带电容触摸），板载 sys-led、蜂鸣器、用户按键，具备串口与网口，正好可以作为被调试对象[[1-2]]。"
  "课程要求使用 Qt 开发串口/网络调试工具，并自行编制指令，通过串口或网络控制开发板的 LED、蜂鸣器等硬件，"
  "同时接收按键响应或触摸操作。")
H2("1.2 设计目标")
P("（1）一个界面同时具备串口调试与网络调试能力，两者共用日志、发送区和统计信息，避免多窗口切换；")
P("（2）设计一套简洁的 ASCII 指令协议，支持 LED、蜂鸣器控制和状态查询，板端能够主动上报按键与触摸事件；")
P("（3）同一份源码分别产出 Windows x64 版与 Linux/ARMv7（armhf）版，界面与功能保持一致；")
P("（4）网络调试同时支持 SSH 与板端代理两条路径：SSH 用于直接执行 shell 命令，代理用于结构化外设控制；")
P("（5）构建、部署过程脚本化，配套文档齐全，便于复现和答辩演示。")
H2("1.3 报告结构")
P("全文共八章。第一章介绍背景与目标；第二章给出需求分析与总体设计；第三章说明硬件资源与软件环境；"
  "第四章分模块阐述实现过程；第五章总结开发中遇到的关键问题及解决办法；第六章给出测试方案与结果；"
  "第七章说明小组分工；第八章总结工作并展望后续改进。附录给出控制协议与部署命令。")

# ---------------------------------------------------------------- 第二章
H1("第二章 需求分析与总体设计")
H2("2.1 功能需求")
P("根据课程要求与调试场景，将功能需求归纳为表 2-1。")
TABLE("表 2-1 功能需求",
      ["编号", "需求", "说明"],
      [["F1", "串口通信", "端口枚举与刷新、波特率/数据位/校验/停止位/流控可配，支持打开与关闭"],
       ["F2", "数据显示", "HEX/ASCII 切换、时间戳、自动换行、关键字过滤、暂停、清空、保存日志"],
       ["F3", "数据发送", "HEX/ASCII、追加 CRLF、定时发送、历史记录、Ctrl+Enter 发送"],
       ["F4", "网络通信", "TCP 客户端、TCP 服务端（多客户端）、UDP、SSH，可配置地址与端口"],
       ["F5", "外设控制", "LED 亮/灭/翻转、蜂鸣器 200 ms/常响/关闭、全部关闭、状态查询"],
       ["F6", "事件上报", "板端按键与触摸事件主动上报，界面实时显示状态与坐标"],
       ["F7", "阶段识别", "从串口输出识别 U-Boot / 内核启动 / Linux，并提示可切网络调试"],
       ["F8", "一键部署", "经串口把板端代理传输到开发板并启动，无需另开终端或 scp"],
       ["F9", "双平台", "Windows x64 与 Linux/ARMv7（armhf）均可运行"]],
      [1.6, 3.0, 12.4])
H2("2.2 非功能需求")
P("兼容性：上位机需同时兼容 Qt 6.11（Windows）与 Qt 5.12.9（开发板），源码只维护一份；"
  "可靠性：串口被占用、网络断开、板端代理退出等情况要有明确提示，不能崩溃或静默失败；"
  "易用性：默认进入串口调试，常用参数预置，网络调试可一键连接；"
  "可维护性：通信层与界面层分离，新增一种通道不影响现有逻辑；构建与部署脚本化。")
H2("2.3 系统总体架构")
P("系统由上位机与板端代理两部分组成。上位机负责界面、日志与协议解析；板端代理负责把文本指令翻译成对"
  "sysfs 与输入设备的实际操作。两者之间可以使用串口，也可以使用 TCP，指令格式完全相同。")
P("上位机内部按职责分为三层：界面层由 MainWindow、DevicePanel、LogView 组成；通信抽象层由 Transport "
  "接口及 SerialTransport、TcpClientTransport、TcpServerTransport、UdpTransport、SshTransport 五个实现组成；"
  "协议层负责按行切分、解析应答与事件。其中 SSH 通道不经过 socket，而是由 QProcess 管理一个常驻 ssh 进程，"
  "把用户输入写入其标准输入、把输出送到日志。模块划分见表 2-2。")
TABLE("表 2-2 模块划分",
      ["模块", "主要文件", "职责"],
      [["主窗口", "mainwindow.h/.cpp", "页面组织、模式切换、收发流水线、统计与状态栏"],
       ["通信抽象", "transport.h/.cpp", "统一的 open/close/send 接口与数据到达信号"],
       ["开发板面板", "devicepanel.h/.cpp", "快捷连接、状态卡片、控制按钮、事件解析"],
       ["日志视图", "logview.h/.cpp", "彩色标签、行内追加、块数上限与自动滚动"],
       ["主题", "theme.h/.cpp", "QSS 样式、图标绘制"],
       ["板端代理", "board/board_agent.py", "TCP/stdio 指令服务、sysfs 与 evdev 操作"],
       ["蜂鸣器驱动", "board/beepd.c", "GPIO 方波输出，驱动无源蜂鸣器"]],
      [2.8, 5.0, 9.2])
H2("2.4 通信流程")
P("以“点亮 LED”为例：用户在开发板面板点击“LED 亮”，DevicePanel 发出 commandRequested 信号；"
  "MainWindow 将指令封装为“LED ON\\r\\n”交给当前 Transport；板端代理按行读取后调用 handle_command，"
  "把参数翻译成对 /sys/class/leds/sys-led/brightness 的写操作，随后回复“OK LED=1”；"
  "上位机收到应答后更新日志与状态卡片。整个过程与底层是串口还是 TCP 无关。")
H2("2.5 关键技术选型")
TABLE("表 2-3 技术选型",
      ["项目", "选择", "理由"],
      [["界面框架", "Qt Widgets", "控件成熟、资源占用低，适合 1024×600 嵌入式屏幕"],
       ["串口", "QSerialPort", "Qt 官方模块，跨平台，信号驱动收发"],
       ["网络", "QTcpSocket/QTcpServer/QUdpSocket", "与串口共用事件循环，便于统一抽象"],
       ["SSH", "本机 OpenSSH 客户端（QProcess）", "免去引入 libssh；密钥认证、PTY 由系统实现"],
       ["板端代理", "Python 3.5 脚本", "免编译、易修改，出厂镜像自带解释器"],
       ["外设访问", "sysfs + evdev", "无需编写内核模块，权限足够即可操作"],
       ["显示后端", "linuxfb", "开发板无窗口系统，直接使用 framebuffer"]],
      [3.0, 5.4, 8.6])
P("界面与串口分别采用 Qt Widgets 和官方 QSerialPort 模块，网络则使用 QTcpSocket、QTcpServer 与 QUdpSocket[[3-4]]，"
  "三者都运行在同一个事件循环上，可以共用一套收发抽象；板端利用出厂镜像自带的 Python 解释器配合 sysfs 与 evdev，"
  "不需要额外编译内核模块或第三方库。")

# ---------------------------------------------------------------- 第三章
H1("第三章 硬件资源与软件环境")
H2("3.1 开发板硬件资源")
TABLE("表 3-1 开发板主要资源",
      ["项目", "参数"],
      [["处理器", "NXP i.MX6ULL，Cortex-A7 单核，主频 528 MHz"],
       ["内存 / 存储", "512 MB DDR3 / 8 GB eMMC"],
       ["显示", "1024×600 RGB 屏，16 bpp framebuffer（/dev/fb0）"],
       ["触摸", "goodix 电容触摸，/dev/input/event1"],
       ["按键", "gpio_keys，/dev/input/event2"],
       ["LED", "sys-led（/sys/class/leds/sys-led）"],
       ["蜂鸣器", "beep（GPIO1_IO01，低有效，无源）"],
       ["串口 / 网口", "调试串口 ttymxc0；以太网 192.168.137.91"]],
      [4.0, 13.0])
H2("3.2 接口与外设使用情况")
P("调试串口 ttymxc0 经 CH340 转为 USB，在 PC 上识别为 COM9，参数 115200-8-N-1，同时是板子的 shell 控制台。"
  "网络侧通过 Windows 的 ICS/WinNAT 共享，板端配置静态地址 192.168.137.91，PC 与板子处于同一网段。")
P("sys-led 与 beep 都是 gpio-leds 设备，通过 brightness 文件控制[[5]]；beep 在设备树中标记为低有效，"
  "且硬件为无源蜂鸣器，这一点直接影响了驱动方案（见 4.5 节）。触摸与按键通过 evdev 上报[[6]]，"
  "代理读取 event1、event2 即可获得原始事件。")
H2("3.3 软件环境与工具链")
TABLE("表 3-2 软件环境",
      ["平台", "版本", "用途"],
      [["Windows", "Windows 11 x64", "上位机开发与运行"],
       ["Qt（PC）", "Qt 6.11.2 MinGW 64-bit", "上位机编译"],
       ["编译器（PC）", "g++ 13.1.0", "上位机编译"],
       ["开发板系统", "Linux 4.1.15 + Qt 5.12.9", "Linux/ARMv7 版运行"],
       ["交叉工具链", "Yocto SDK（gcc 5.3.0，glibc 2.23）", "Linux/ARMv7 版编译"],
       ["虚拟机", "Ubuntu 16.04 + fsl-imx-x11 SDK", "交叉编译环境"],
       ["SSH 客户端", "Windows OpenSSH 9.x", "SSH 通道（需免密登录）"]],
      [4.2, 8.0, 4.8])
H2("3.4 硬件约束对设计的影响")
P("第一，蜂鸣器没有接 PWM，而是普通 GPIO（gpio-leds 节点）：文档标注为有源器件、写 brightness 即可，"
  "但实测恒电平只有轻微咔声，最终以软件输出方波为主、直接写 brightness 作兜底；"
  "第二，板端没有窗口管理器，多个全屏程序会直接争用 framebuffer，调试时需要先停掉系统自带的界面程序；"
  "第三，屏幕只有 1024×600，三栏布局必须做响应式处理；第四，板端内存有限，交叉编译时需要限制并行任务数。")

# ---------------------------------------------------------------- 第四章
H1("第四章 系统实现")
H2("4.1 上位机通信抽象")
P("为了让串口与网络共用一套收发逻辑，定义了 Transport 抽象基类，包含 open、close、isOpen、describe、"
  "send 五个纯虚函数，以及 opened、closed、dataReceived、errorText、infoText 五个信号。五个子类分别封装 "
  "QSerialPort、QTcpSocket、QTcpServer、QUdpSocket 与系统 ssh 客户端[[3-4]]。主窗口只持有 Transport 指针，切换模式时重建具体对象，"
  "日志、发送、统计代码完全不用修改。")
P("TCP 服务端需要支持多客户端：每接入一个连接就保存 socket 并连接 readyRead，发送时遍历所有客户端广播；"
  "UDP 则绑定本地端口，收到数据报后统一走 dataReceived。所有 socket 在创建时都显式设置为无代理，"
  "避免被系统代理拦截（见 5.1 节）。")
H2("4.2 界面与交互")
P("主界面采用三栏布局：左栏为连接参数与通信统计，中栏为数据日志与发送区，右栏为开发板控制面板。"
  "顶部是模式分段控件、连接状态胶囊和控制面板开关。日志区使用深色终端风格，RX、TX、事件分别用蓝、绿、"
  "橙三种颜色标识，便于快速区分方向。")
P("窄屏适配是嵌入式界面的重点。窗口宽度不足时，右侧面板默认收起；点开控制面板时，用面板替换左栏，"
  "保证日志区仍有足够宽度。判断依据不是逻辑像素，而是“几何宽度 × 缩放因子”得到的物理宽度，"
  "原因见 5.8 节。")
H2("4.3 日志与协议解析")
P("日志视图在 QPlainTextEdit 基础上扩展了彩色标签与行内追加能力[[3]]，并限制最大块数，防止长时间运行后内存膨胀。"
  "显示层支持 HEX/ASCII 切换、时间戳、自动换行、自动滚动、关键字过滤与暂停；暂停时仍继续计数，恢复后不影响统计。")
P("板端 shell 的提示符带 ANSI 颜色控制符，按原始字节显示会看到“[1;31m”之类的乱码。日志视图在文本模式下"
  "增加 ANSI 解析：识别 SGR 参数并按终端配色渲染前景色，加粗映射为高亮色；光标移动、清行等其余控制序列"
  "直接丢弃，被拆包的转义前缀暂存到下一包再解析。该项可在工具栏关闭，关闭后恢复显示原始字节。"
  "发送区只负责“把字节发出去”，不再放置 PING、LED 之类的协议按钮，避免与右侧按通道翻译的快捷指令重复。")
P("串口数据是字节流，一次 readAll 往往只拿到半行。如果每个数据包都新起一行，“STATUS LED=1 BEEP=0”会被拆成"
  "好几行，很难阅读。为此在接收流水线中维护 m_rxLineOpen 标志：上一包没有以换行结束时，直接把新内容追加到"
  "当前行；收到换行后再结束该行。这样既保留了终端的实时感，又不会把一句话拆散。")
P("协议解析按行进行：收到的字节先进入缓冲区，遇到“\\n”就切出一行，去掉“\\r”后交给 DevicePanel。"
  "以 EVT 开头的行按事件处理，STATUS 行解析键值对更新状态卡片，OK/ERR/PONG/VER 则作为应答显示。")
H2("4.4 板端代理")
P("板端代理 board_agent.py[[7]] 采用多线程结构：主线程负责参数解析与信号处理；TCP 服务线程接受连接，"
  "每个客户端一个线程按行读取指令；stdio 模式直接读取标准输入，供串口控制台使用（该模式下通过 termios 关闭"
  "终端回显，避免指令被重复显示[[8]]）；另有两个线程分别读取"
  "按键与触摸设备。所有应答与事件通过 broadcast 同时发给 TCP 客户端和标准输出，因此串口与网络两种连接"
  "看到的内容一致。")
P("代理还支持 UDP 监听：一个数据报按行拆成若干指令，应答直接发回来源地址；事件同样会广播给最近发过数据的"
  "UDP 端点。TCP 与 UDP 默认都监听 8888，由 /etc/init.d/snt-agent 在 rc5 阶段自启，板子重启后无需手工启动。")
P("指令处理集中在 handle_command：LED 系列调用 led_set 或 led_blink，BEEP 系列启动 beepd 或设置标志，"
  "STATUS 汇总当前状态，未知指令返回 ERR。按键事件除了上报 EVT KEY，还会顺带翻转 LED，方便现场确认板端"
  "确实收到了操作。代码保持 Python 3.5 兼容，不使用 f-string 等新语法；beepd 子进程统一 wait 回收，"
  "避免反复开关蜂鸣器产生僵尸进程。")
H2("4.5 蜂鸣器驱动")
P("设备树把蜂鸣器接成 gpio-leds 节点（GPIO1_IO01，低有效）。正点原子文档标注该器件为有源蜂鸣器，"
  "理论上写 brightness 即可发声；但在本板上给恒定电平只有一声轻微的“咔”，听不到持续提示音，"
  "说明实际器件或驱动能力与文档描述存在差异。")
P("为兼容两种情况，代理优先调用 beepd 输出方波，beepd 不存在时退回直接写 brightness。beepd 用 nanosleep "
  "在 brightness 文件上翻转电平[[5]]：")
CODE(["beepd 2700 200     # 2.7 kHz，响 200 ms",
      "beepd 2700 0       # 持续鸣响，收到 SIGTERM 停止"])
P("程序打开文件后循环写入 1/0，每个半周期睡眠 500000/f 纳秒；收到 SIGTERM 或达到设定时长后把 GPIO 拉低再退出。"
  "代理在 BEEP ON 时启动常驻进程并记录句柄，BEEP OFF 时终止进程并 wait 回收。实测该蜂鸣器的谐振点约在 2–3 kHz，"
  "因此默认取 2.7 kHz，并提供 BEEP FREQ 指令以便现场调整。")
H2("4.6 交叉编译与部署")
P("板端出厂镜像只有 Qt 运行库和 moc/uic/rcc，没有编译器。最初在板子上临时搭建了一套 glibc 2.23 对应的 "
  "armhf 工具链，可以编译但速度较慢，而且依赖板子在线。后来改用正点原子虚拟机中的 Yocto SDK[[1]]"
  "（fsl-imx-x11/4.1.15-2.1.0），其中自带 Qt 5.12.9 的头文件、库与 qmake，与板载镜像同源，"
  "全工程 make -j4 约 3.5 秒即可完成。")
P("部署脚本把源码打包上传到虚拟机、source 环境脚本、执行 qmake 与 make，再把二进制取回；板端启动脚本 run.sh "
  "负责设置 QT_QPA_PLATFORM=linuxfb、QT_QPA_FONTDIR 字体目录，并在启动前停掉会抢占 framebuffer 的系统界面程序。")

H2("4.7 SSH 通道")
P("网络调试如果只能连板端代理，就仍然受限于“代理实现了什么”。为此增加 SSH 通道：不引入 libssh，而是用 "
  "QProcess 启动本机 OpenSSH 客户端，并保持一个常驻会话。连接时先用一条 echo 探活，拿到明确的身份认证错误；"
  "再以 ssh -tt 分配伪终端，只登录一次，之后所有命令都写入同一个 shell。由于板子的 sshd 只提供 ssh-rsa "
  "主机密钥，启动参数显式加 HostKeyAlgorithms=+ssh-rsa 与 PubkeyAcceptedKeyTypes=+ssh-rsa，否则现代客户端"
  "会直接拒绝握手。")
P("会话有两种形态。命令模式关闭回显、把 PS1 清空，每条命令后追加 echo __SNT_DONE__$?，读到标记即认为该命令结束，"
  "输出里只剩结果与退出码，适合批量取数据；终端模式保留提示符与回显，输入框回车即发送并清空，提示符会随目录变化，"
  "更接近直接在板子上敲命令。两种模式共用同一个会话，cd、export、alias 都能保持。")
P("输出清洗包括三步：剥离 CSI/OSC 控制序列；去掉命令回显与残留提示符；按结束标记切分并丢弃空行。"
  "单条命令超过 20 秒会提示超时并放行后续命令。受限于日志视图不是终端模拟器，top、vim 这类全屏程序仍无法正常显示。")

H2("4.8 调试阶段识别与一键部署")
P("串口对端可能是 U-Boot、正在启动的内核，或已经就绪的 Linux，三者能接受的操作完全不同。工具在接收流水线里"
  "维护最近 6 KB 的输出，先剥离 ANSI 控制符，再按“最近出现”的关键字判定阶段：U-Boot 20xx、Hit any key 判为 "
  "U-Boot；Starting kernel、Booting Linux 判为内核启动；login:、root@ 判为 Linux。取最近位置而不是“出现过”，"
  "板子重启时才能从 Linux 判回 U-Boot。需要先剥 ANSI，是因为彩色提示符把 root 与 @ 之间插入了 ESC[m，"
  "直接匹配 root@ 永远失败——这一点是实测踩出来的。阶段只显示在顶栏，不拦截任何串口收发。")
P("识别到 Linux 后可以一键探测地址：串口执行 ip -4 addr show eth0（失败则退回 ifconfig），用正则取第一个 inet "
  "地址填入网络面板。另一项是一键部署代理：把编译进 qrc 的 board_agent.py 做 base64、按 76 字符分行，"
  "以 256 字节/30 ms 的节奏写进串口，避免 tty 输入缓冲溢出；板端解码后校验 AGENT_OK 与字节数。实测 16 KB "
  "的脚本约 3 秒传完，MD5 与本地一致，不需要 scp 或额外网络。")

H2("4.9 快捷指令的多通道适配")
P("同一个“LED 亮”在不同通道下的含义并不相同：板端代理认的是 LED ON；Linux 只认 sysfs 写入；U-Boot 根本没有 "
  "LED 服务。因此快捷指令不再固定发送协议文本，而是按当前通道翻译。代理通道发 LED ON；shell 通道发"
  "“echo none > sys-led/trigger; echo 1 > sys-led/brightness”，先切走 heartbeat 触发再写亮度；"
  "识别到 U-Boot 时按钮置灰并提示没有外设服务。")
P("串口模式下还要判断对端到底是代理还是 shell。实现上比较同一段输出里提示符与代理应答谁更靠后：出现 "
  "root@ 判为 shell，出现 PONG、OK LED=、STATUS LED= 或 ERR UNKNOWN_CMD 判为代理；默认按 shell 处理，"
  "若代理回了 ERR UNKNOWN_CMD 则自动切回协议。另对同一指令做 150 ms 去重，避免双击让 LED TOGGLE 连发两次。")

# ---------------------------------------------------------------- 第五章
H1("第五章 关键问题与解决方案")
H2("5.1 系统代理导致局域网连接失败")
P("现象：串口功能正常，但连接 192.168.137.91:8888 时立即失败，日志提示“The proxy type is invalid for this operation”。"
  "同一地址用 Python 脚本却能连通。")
P("原因是 Qt 默认可能采用系统代理设置[[3]]，而本机安装了代理软件，局域网地址被当作需要代理的请求，代理类型又不支持"
  "TCP 直连。解决办法是在程序启动时调用 QNetworkProxy::setApplicationProxy 设置为 NoProxy，"
  "并在每个 socket 上再次显式设置，确保调试工具始终直连开发板。")
H2("5.2 串口分包造成的显示错乱")
P("串口一次 readAll 可能只返回半个报文，直接按包换行会把一条 STATUS 应答拆成多行。解决方式是在接收端维护"
  "“当前行是否结束”的状态，未结束时追加到同一行，收到换行才结束。这样既不需要等待完整帧，也不会破坏可读性。")
H2("5.3 LED 写入无效与蜂鸣器不响")
P("现象：向 /sys/class/leds/sys-led/brightness 写 1，回读也是 1，但灯仍然按心跳节奏闪烁；蜂鸣器写 brightness 只有"
  "一声轻微咔响。")
P("LED 的原因是该节点默认绑定 heartbeat 触发器，内核会周期性覆盖 brightness，用户态写入立刻被改回去。"
  "按正点原子文档先执行 echo none > trigger 解除触发，再写 brightness 才有效。蜂鸣器则与文档描述不一致："
  "文档标注为有源器件、写 1 即响，实测恒电平无声，最终保留 beepd 方波方案并兼容直接写 brightness。"
  "这个教训是：外设行为要以板上实测为准，文档只作起点。")
H2("5.4 串口彩色提示符显示成乱码")
P("现象：串口连上板端 shell 后，日志出现 “[1;31mroot[m@[1;34mATK-IMX6U:[m/#”，完全没法读。")
P("原因是板子的 PS1 带 ANSI 颜色控制符，这些是 0x1B 开头的转义序列，终端会解释成颜色，而字节查看器只会照原样显示。"
  "解决办法是在日志层实现 SGR 解析：识别 0/1/22、30–37、90–97 等参数并按终端配色渲染，加粗映射为高亮色；"
  "光标移动、清行等其余 CSI/OSC 序列直接丢弃。转义序列可能被串口拆包，未完成的前缀暂存到下一包再拼接。"
  "该功能可关闭，便于观察协议原始字节。")
H2("5.5 板端代理与 shell 共用串口")
P("现象：同一块板子，前一分钟发 STATUS 还能回 OK，重启后又变成 “-sh: STATUS: command not found”；"
  "反过来，发 ls 有时回 ERR UNKNOWN_CMD。")
P("原因是串口控制台只有一个：代理以 --stdio 运行时占住 ttymxc0，输入被 Python 读走，shell 收不到；"
  "代理退出后 shell 回来，协议指令又没人认识。两者返回的错误码不同，正好可以据此判断对端是谁。"
  "解决办法有三层：代理增加 EXIT/QUIT，收到后回 BYE 并退出，把控制台还给 shell；界面增加“后台启动代理”，"
  "让代理以 --tcp 8888 --daemon 运行，串口始终留给 shell；快捷指令按对端自动翻译，shell 发 sysfs 命令、"
  "代理发协议指令。")
H2("5.6 SSH 每条命令独立会话")
P("现象：SSH 连上后 cd /etc，再 ls 仍然列出家目录；ll 报 command not found。")
P("原因是早期实现把每行命令交给一次独立的 ssh 进程执行，等于每次新开一个非交互 sh：cd 执行完进程就退出，"
  "目录自然不保留；非交互 shell 也不加载别名，ll 不存在。")
P("改为常驻 PTY 会话后，只登录一次，cd、export、alias 都在同一 shell 内生效；再提供终端模式，保留提示符与回显，"
  "输入框回车即发送，提示符会随目录变化。输出侧剥离 ANSI、回显与提示符，并按 __SNT_DONE__ 标记切分，"
  "既保留终端手感，又不把控制符灌进日志。")
H2("5.7 linuxfb 字体缺失与系统界面抢屏")
P("Linux/ARMv7 版首次运行时界面只有色块没有文字，日志提示找不到字体目录。linuxfb 后端不会自动使用 fontconfig，"
  "需要显式指定 QT_QPA_FONTDIR=/usr/share/fonts/ttf。另一个问题是板载 systemui 会持续在左上角绘制时钟，"
  "与我们的全屏窗口争用 framebuffer，启动脚本中先将其停止，退出后可手动恢复。")
H2("5.8 窄屏布局判断失效")
P("在 1024×600 上，三栏被挤在一起，左侧统计卡被截断。排查发现 Qt 在 linuxfb 下报告的缩放因子并非总是 1.0，"
  "按 availableGeometry 的逻辑宽度判断会失效。改为用“几何宽度 × devicePixelRatio”得到物理宽度，"
  "再与阈值比较，窄屏时用控制面板替换左栏，问题解决。")
H2("5.9 Qt 5 与 Qt 6 的源码兼容")
P("上位机在 Windows 上用 Qt 6.11 编译，板端是 Qt 5.12.9，两者 API 存在差异。处理方式有三点："
  "用宏兼容 QString::SkipEmptyParts 与 Qt::SkipEmptyParts；按钮组的信号在 Qt5 用 buttonClicked(int)、"
  "在 Qt6 用 idClicked，按版本条件编译；代码只使用 C++11 语法，避免板端 gcc 5.3 不支持的新特性。")

# ---------------------------------------------------------------- 第六章
H1("第六章 系统测试与结果分析")
H2("6.1 测试环境")
TABLE("表 6-1 测试环境",
      ["项目", "配置"],
      [["上位机", "Windows 11 x64，Qt 6.11.2，COM9（CH340，115200）"],
       ["开发板", "i.MX6ULL，Linux 4.1.15，Qt 5.12.9，192.168.137.91"],
       ["连接方式", "串口 COM9；TCP 192.168.137.91:8888"],
       ["板端代理", "board_agent.py --tcp 8888 / --stdio"]],
      [4.0, 13.0])
H2("6.2 功能测试")
TABLE("表 6-2 功能测试用例",
      ["编号", "操作", "预期结果", "结果"],
      [["T1", "打开 COM9，115200", "状态栏显示已连接，按钮变为关闭串口", "通过"],
       ["T2", "串口发送 STATUS", "收到 STATUS LED=… 且整行显示", "通过"],
       ["T3", "点击“LED 亮”", "板载 LED 点亮，回复 OK LED=1", "通过"],
       ["T4", "点击“蜂鸣 常响/关”", "蜂鸣器鸣响/停止，无残留进程", "通过"],
       ["T5", "TCP 连接 192.168.137.91:8888", "连接成功并自动同步状态", "通过"],
       ["T6", "点击“查询状态”", "面板显示 LED/蜂鸣器/按键/触摸", "通过"],
       ["T7", "按下板载按键", "日志出现 EVT KEY，按键卡片变为按下", "通过"],
       ["T8", "触摸屏幕", "日志出现 EVT TOUCH，坐标刷新", "通过"],
       ["T9", "结束板端代理", "上位机提示断开并复位按钮", "通过"],
       ["T10", "Linux/ARMv7 版运行", "1024×600 正常显示中文与三栏布局", "通过"],
       ["T11", "串口接收彩色提示符", "按 ANSI 配色显示，无 ESC 转义乱码", "通过"],
       ["T12", "重启开发板观察顶栏", "阶段依次显示 U-Boot、内核启动、Linux 就绪", "通过"],
       ["T13", "Linux 下点“探测 IP”", "网络面板自动填入 192.168.137.91", "通过"],
       ["T14", "点“部署代理”", "日志提示部署完成并显示 AGENT_OK 与字节数", "通过"],
       ["T15", "SSH 连接 22 端口", "状态栏显示 SSH root@192.168.137.91:22", "通过"],
       ["T16", "SSH 终端模式 cd /etc 后 pwd", "返回 /etc，提示符同步变化", "通过"],
       ["T17", "SSH 下点“LED 亮”", "发送 echo none…brightness，回 OK，LED=1", "通过"],
       ["T18", "代理连接后发 EXIT", "回 BYE，进程退出、8888 端口关闭", "通过"],
       ["T19", "UDP 发 STATUS", "收到 STATUS LED=… 回包", "通过"]],
      [1.2, 5.6, 8.4, 1.8])
PB()
H2("6.3 运行结果")
P("图 6-1 为串口模式下的界面：通过 COM9 启动板端代理后发送 LED ON 与 STATUS，日志中可以看到发送记录、"
  "应答以及右侧状态卡片的同步变化。")
FIG(os.path.join(SHOT, "ui_serial.png"), "图 6-1 串口模式下的外设控制", 14.6)
P("图 6-2 为网络模式：上位机以 TCP 客户端连接 192.168.137.91:8888，点击“LED 亮”“蜂鸣 常响”后，"
  "板端返回 OK，状态卡片分别显示“点亮”和“鸣响”。")
FIG(os.path.join(SHOT, "ui_control.png"), "图 6-2 网络模式下的外设控制", 14.6)
P("图 6-3 为 Linux/ARMv7 版在 i.MX6ULL 开发板 1024×600 屏幕上的运行效果。窄屏下左栏自动让位给控制面板，"
  "界面元素完整，中文显示正常。")
FIG(os.path.join(SHOT, "arm_board.png"), "图 6-3 Linux/ARMv7 版在 i.MX6ULL 上的运行效果", 13.2)
H2("6.4 性能与稳定性")
P("在虚拟机中使用 Yocto SDK 交叉编译，全工程增量构建约 2 秒、完整构建约 3.5 秒；板端本地编译约 2–4 分钟。"
  "Linux/ARMv7 版从启动到界面出现约 1–2 秒。连续执行 200 次 LED 开关与蜂鸣器开关，未出现进程残留、内存持续增长或界面卡顿；"
  "反复插拔串口、断开网络后重新连接，程序均能回到可用状态。")
H2("6.5 结果分析")
P("测试结果表明，串口与网络两条链路的功能一致，协议解析稳定，外设控制与事件上报均达到设计要求。"
  "串口方式不需要额外服务，适合快速排查；网络方式可以多客户端同时观察，适合演示。两者共用一套协议与界面逻辑，"
  "降低了维护成本。")

# ---------------------------------------------------------------- 第七章
H1("第七章 项目分工与贡献")
P("项目按“界面与串口”“网络与协议”“板端与测试”三部分分工，接口先行、每日联调，具体如表 7-1。")
TABLE("表 7-1 小组分工",
      ["成员", "主要工作"],
      [["吴庭轩", "上位机界面与交互（三栏布局、QSS 主题、日志视图）、串口模块、发布打包"],
       ["胡峻玮", "网络模块（TCP 客户端/服务端、UDP）、Transport 抽象、控制协议设计与联调"],
       ["俞柯名", "板端代理 board_agent、蜂鸣器方波驱动 beepd、交叉编译环境与系统测试、文档整理"]],
      [2.6, 14.4])
P("协作方式上，三人先在协议与接口上达成一致（Transport 的方法与信号、ASCII 指令表），再各自实现；"
  "代码统一提交到 Git 仓库，按功能分支开发，联调时以板端实际响应为准，问题记录在文档中闭环。")

# ---------------------------------------------------------------- 第八章
H1("第八章 总结与展望")
H2("8.1 工作总结")
P("本课程设计完成了一套串口/网络集成调试助手，实现了串口调试、TCP/UDP 网络调试、开发板外设控制与事件上报，"
  "并同一份源码产出 Windows 与 ARM 两个版本。开发过程中处理了系统代理拦截、串口分包、无源蜂鸣器驱动、"
  "linuxfb 字体与抢屏、窄屏布局判断、Qt5/Qt6 兼容等问题，形成了可复现的构建与部署脚本。")
H2("8.2 不足与改进方向")
P("（1）SSH 终端仍是行模式：日志视图没有字符矩阵，top、vim 等全屏程序无法正常渲染，"
  "后续可引入 libvterm 一类终端模拟库，把 PTY 输出按屏幕缓冲区绘制；"
  "（2）板端代理协议为明文 ASCII，没有校验字段，长距离或干扰下可能出现粘包、错包，可增加长度前缀与 CRC；"
  "（3）阶段识别是关键字启发式，遇到被裁掉 banner 的 U-Boot 或自定义提示符会判不出，"
  "可增加手动指定阶段的入口；"
  "（4）网络断开后需要手动重连，可加入自动重连与心跳保活；"
  "（5）ARM 包尚未纳入持续集成，可在 CI 中维护交叉编译环境，实现打 tag 自动出包。")
H2("8.3 展望")
P("这套工具的核心是“通道抽象 + 文本协议 + 板端代理”，把这三部分解耦后，很容易扩展到更多设备："
  "增加新的 Transport 即可支持蓝牙或 MQTT；板端代理增加指令即可控制传感器、继电器；"
  "SSH 通道换成终端模拟控件后，还能当作通用远程终端使用；"
  "配合日志回放与脚本化发送，还可以用于自动化测试。")

# ---------------------------------------------------------------- 参考文献
H1("参考文献", newpage=True)
refs = [
    "[1] 正点原子. i.MX6ULL 开发指南（Linux 驱动开发）[Z]. 广州: 正点原子, 2021.",
    "[2] NXP Semiconductors. i.MX 6ULL Applications Processor Reference Manual[Z]. 2019.",
    "[3] Qt Group. Qt 6 Documentation[EB/OL]. https://doc.qt.io/, 2026.",
    "[4] Qt Group. Qt Serial Port[EB/OL]. https://doc.qt.io/qt-6/qtserialport-index.html, 2026.",
    "[5] Linux Kernel Organization. LED Subsystem[EB/OL]. https://www.kernel.org/doc/html/latest/leds/, 2026.",
    "[6] Linux Kernel Organization. Input Subsystem[EB/OL]. https://www.kernel.org/doc/html/latest/input/, 2026.",
    "[7] Python Software Foundation. Python 3 Documentation[EB/OL]. https://docs.python.org/3/, 2026.",
    "[8] IEEE Std 1003.1. Termios — Serial Programming Interface[S]. 2018.",
]
for r in refs:
    p = doc.add_paragraph(style="报告正文")
    # 左对齐 + 悬挂缩进：避免长 URL 在两对齐下把词间距拉开
    p.alignment = WD_ALIGN_PARAGRAPH.LEFT
    p.paragraph_format.first_line_indent = Cm(-1.0)
    p.paragraph_format.left_indent = Cm(1.0)
    p.paragraph_format.space_after = Pt(2)
    p.add_run(r)

# ---------------------------------------------------------------- 附录
H1("附录 A 控制协议", newpage=True)
P("协议为 ASCII 文本，每行以“\\n”或“\\r\\n”结束，可用串口或 TCP 传输。")
TABLE("表 A-1 指令与应答",
      ["指令", "说明", "返回"],
      [["PING", "心跳检测", "PONG"],
       ["VER", "查询板端版本", "VER BoardAgent 1.0"],
       ["STATUS", "查询全部状态", "STATUS LED=1 BEEP=0 KEY=0 TOUCH=512,300"],
       ["LED ON / OFF / TOGGLE", "控制 sys-led", "OK LED=1"],
       ["LED BLINK 400", "按周期闪烁", "OK BLINK=400"],
       ["BEEP ON / OFF", "蜂鸣器常响 / 关闭", "OK BEEP=1"],
       ["BEEP 200", "鸣响 200 ms", "OK BEEP=200"],
       ["BEEP FREQ 2700", "设置方波频率", "OK FREQ=2700"],
       ["KEY?", "读取按键状态", "KEY=0"]],
      [4.4, 6.6, 6.0])
P("板端主动上报：EVT KEY DOWN|UP <code>、EVT TOUCH DOWN|MOVE|UP <x> <y>、EVT LED <0|1>。")

H1("附录 B 部署与运行", newpage=True)
P("（1）板端代理（网络方式）：")
CODE(["python3 /root/board_agent.py --tcp 8888 --daemon --quiet"])
P("（2）板端代理（串口方式，占用调试控制台）：")
CODE(["python3 /root/board_agent.py --stdio --tcp 8888 --quiet"])
P("（3）Linux/ARMv7 版界面：")
CODE(["cd /root/SerialNetTool",
      "./run.sh --tcp 127.0.0.1:8888 --panel"])
P("（4）PC 版：")
CODE(["SerialNetTool.exe --serial COM9:115200",
      "SerialNetTool.exe --tcp 192.168.137.91:8888 --panel"])

doc.save(OUT)
print("saved:", OUT)
print("paragraphs:", len(doc.paragraphs), "tables:", len(doc.tables), "images:", len(doc.inline_shapes))
