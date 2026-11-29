# -*- coding: utf-8 -*-
"""UI 自动化：键盘激活按钮完成串口/网络控制演示并截图。"""
import ctypes
import ctypes.wintypes as wt
import subprocess
import sys
import time

from PIL import Image
from pywinauto import Desktop

EXE = r"D:\Documents\大三上\嵌入式系统\嵌入式系统课设\Qt构建串口调试软件\dist\PC\SerialNetTool.exe"
OUT = sys.argv[1] if len(sys.argv) > 1 else "docs/screens/ui_serial.png"
ARGS = sys.argv[2:] or ["--serial", "COM9:115200"]

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
user32.SetProcessDPIAware()


class BIH(ctypes.Structure):
    _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG),
                ("biPlanes", wt.WORD), ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", wt.LONG),
                ("biYPelsPerMeter", wt.LONG), ("biClrUsed", wt.DWORD),
                ("biClrImportant", wt.DWORD)]


class BI(ctypes.Structure):
    _fields_ = [("bmiHeader", BIH), ("bmiColors", wt.DWORD * 3)]


def grab(hwnd, path):
    r = wt.RECT()
    user32.GetWindowRect(hwnd, ctypes.byref(r))
    w, h = r.right - r.left, r.bottom - r.top
    hdc = user32.GetWindowDC(hwnd)
    mem = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mem, bmp)
    user32.PrintWindow(hwnd, mem, 2)
    bi = BI()
    bi.bmiHeader.biSize = ctypes.sizeof(BIH)
    bi.bmiHeader.biWidth = w
    bi.bmiHeader.biHeight = -h
    bi.bmiHeader.biPlanes = 1
    bi.bmiHeader.biBitCount = 32
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(mem, bmp, 0, h, buf, ctypes.byref(bi), 0)
    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mem)
    user32.ReleaseDC(hwnd, hdc)
    Image.frombuffer("RGB", (w, h), buf, "raw", "BGRX", 0, 1).save(path)
    print("saved", path, (w, h))


def press(dlg, title):
    btns = dlg.descendants(title=title, control_type="Button")
    if not btns:
        print("not found:", title)
        return False
    b = btns[-1]
    b.set_focus()
    time.sleep(0.2)
    b.type_keys("{SPACE}")
    print("pressed:", title)
    time.sleep(1.2)
    return True


proc = subprocess.Popen([EXE] + ARGS)
dlg = Desktop(backend="uia").window(title_re=".*调试终端.*")
dlg.wait("exists ready", timeout=20)
time.sleep(5)
dlg.set_focus()
time.sleep(0.8)

if "--serial" in ARGS:
    press(dlg, "通过串口启动板端服务")
    time.sleep(3.5)
    press(dlg, "LED 亮")
    press(dlg, "查询状态")
else:
    press(dlg, "LED 亮")
    press(dlg, "蜂鸣 常响")
    press(dlg, "查询状态")

time.sleep(1.2)
grab(dlg.handle, OUT)

if "--serial" not in ARGS:
    press(dlg, "蜂鸣 关")
    press(dlg, "LED 灭")

print("pid", proc.pid)
