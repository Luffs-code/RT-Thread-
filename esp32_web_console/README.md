# ESP32-S3 AI植物医生网页

这个目录包含新版手机控制台界面。

## 文件

- `index.html`：可直接在浏览器中预览。若没有 `/api/status`，会自动显示示例数据。
- `esp32_plant_doctor/esp32_page.h`：Arduino 工程使用的 `PROGMEM` 页面。
- `esp32_plant_doctor/esp32_plant_doctor.ino`：可直接用 Arduino IDE 打开的 ESP32-S3 主程序。
- `generate_header.ps1`：将 `index.html` 转成 Arduino 头文件的同步脚本。
- `update_header.cmd`：修改 `index.html` 后双击它，即可重新生成 `esp32_page.h`。
- `preview_server.js`：本地预览时模拟 ESP32 的 `/api/status` 接口。

## 当前接口

页面每 2 秒请求一次：

```text
GET /api/status
```

兼容当前返回字段：

```json
{
  "soil": 35,
  "adc": 1409,
  "rssi": -7,
  "stm_online": true,
  "dht_error": true
}
```

可选扩展字段：

```json
{
  "temp": 26.4,
  "humidity": 61,
  "lux": 820,
  "mode": "auto",
  "pump": false,
  "ai_status": "local"
}
```

未返回扩展字段时，界面会明确显示“未接入”，不会伪造传感器数据。

## 放入 Arduino 工程

1. 将 `esp32_page.h` 复制到 `.ino` 文件所在目录。
2. 在 `.ino` 顶部加入：

```cpp
#include "esp32_page.h"
```

3. 删除原来的 `const char PAGE[] PROGMEM = R"HTML(...)HTML";`，避免重复定义。
4. 根路径保持返回 `PAGE`。例如使用 `WebServer`：

```cpp
server.on("/", HTTP_GET, []() {
  server.send_P(200, "text/html; charset=utf-8", PAGE);
});
```

5. 保留现有 `/api/status` 路由，重新编译并烧录。

当前版本通过 `POST /api/control` 发送控制指令。STM32 端需要实现下文所述的
`esp_*` 命令与 `@ACK` 应答协议，网页只有收到匹配应答后才显示执行成功。

## 双向链路测试

网页的“测试通信”按钮会调用 `POST /api/control`，ESP32 发送 `esp_ping <token>` 到 STM32，STM32 返回 `@ACK,PING,<token>` 后网页显示“往返正常”。STM32 工程 `PlantHealthcare-V/applications/main.c` 已加入该 MSH 命令。需要先烧录 STM32，再烧录 ESP32。

## 灌溉控制

- 自动模式：水泵继续由 STM32 的土壤湿度控制任务管理。
- 手动模式：网页可以执行“浇水 3 秒”和“立即停止”。
- STM32 将任何远程单次运行限制在最多 5 秒，超时后独立关闭水泵。
- 切换自动/手动模式时会先关闭水泵，避免控制权切换时误动作。
- 网页收到匹配的 STM32 ACK 后才显示指令成功。

## 备用直连热点

ESP32 启动后会同时创建备用热点：

```text
Wi-Fi：PlantDoctor-ESP32
密码：12345678
网页：http://192.168.4.1
```

手机热点不稳定时，关闭手机热点，直接连接 `PlantDoctor-ESP32` 即可打开控制台。

## 本地预览

电脑安装 Node.js 后，在此目录运行：

```powershell
node preview_server.js 8766
```

然后打开 `http://127.0.0.1:8766`。预览服务器会模拟当前 ESP32 的接口数据。

## 国赛固定入口

ESP32 使用 `WIFI_AP_STA` 双模式，同时保留两个连接：

```text
本地控制台 Wi-Fi：PlantDoctor-ESP32
密码：               12345678
固定页面：           http://192.168.4.1
外部联网热点：       PlantAI
```

本地热点固定使用 `192.168.4.1`，最多允许 4 台设备连接。内置门户 DNS
会将 Android、iOS/macOS 和 Windows 的常见联网检测请求引导到控制台。
若手机没有自动弹出页面，手动打开 `http://192.168.4.1` 即可。即使
`PlantAI` 外部网络离线，本地页面和 STM32 控制功能也仍然可用。

## 国赛入口二维码

运行二维码生成脚本：

```powershell
python .\generate_competition_qr.py
```

生成结果位于 `competition_assets`，其中 Wi-Fi 二维码用于连接
`PlantDoctor-ESP32`，网址二维码用于打开固定入口。浏览器打开
`competition_entry.html` 可直接预览或按 A4 纵向打印入口卡。

可直接打印的成品位于：

```text
output/pdf/AI_Plant_Doctor_Competition_Entry.pdf
```

如需重新生成 PDF，运行：

```powershell
python .\generate_competition_entry_pdf.py
```

## AI 诊断网关

`ai_gateway` 目录提供电脑端诊断服务。ESP32 通过该服务调用云端 AI，
避免把 API Key 写入固件。未配置云端服务或现场断网时，网关会返回明确标记的
本地规则诊断。当前云端服务预设为阿里云百炼通义千问 `qwen-plus`，配置方式与
接口说明见 `ai_gateway/README.md`。
