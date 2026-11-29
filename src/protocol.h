#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QString>

/*
 * 开发板控制协议（ASCII 文本，行结束符 \r\n）
 * 上位机 -> 开发板：
 *   PING                     心跳            -> PONG
 *   VER                      版本            -> VER BoardAgent 1.0
 *   STATUS                   查询状态        -> STATUS LED=1 BEEP=0 KEY=0 TOUCH=512,300
 *   LED ON|OFF|TOGGLE                        -> OK LED=1
 *   LED BLINK <周期ms>                       -> OK BLINK=500
 *   BEEP ON|OFF                              -> OK BEEP=1
 *   BEEP <时长ms>                            -> OK BEEP=200
 *   KEY?                     读取按键状态    -> KEY=0
 *   ECHO <文本>                              -> ECHO <文本>
 *
 * 开发板 -> 上位机（异步事件）：
 *   EVT KEY DOWN <code> / EVT KEY UP <code>
 *   EVT TOUCH DOWN <x> <y> / MOVE / UP
 *   EVT BOOT
 */

namespace Proto {

static const char *const kLedOn      = "LED ON";
static const char *const kLedOff     = "LED OFF";
static const char *const kLedToggle  = "LED TOGGLE";
static const char *const kBeepOn     = "BEEP ON";
static const char *const kBeepOff    = "BEEP OFF";
static const char *const kStatus     = "STATUS";
static const char *const kPing       = "PING";
static const char *const kVersion    = "VER";
static const char *const kKeyQuery   = "KEY?";
static const char *const kAgentStart = "python3 /root/board_agent.py --stdio --tcp 8888 --quiet";

inline QString ledBlink(int ms)  { return QString("LED BLINK %1").arg(ms); }
inline QString beepFor(int ms)   { return QString("BEEP %1").arg(ms); }

} // namespace Proto

#endif // PROTOCOL_H
