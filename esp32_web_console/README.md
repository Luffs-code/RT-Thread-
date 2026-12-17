# ESP32-S3 网页控制台与养护诊断

[返回项目首页](../README.md) · [网页源码](index.html) · [ESP32-S3 固件](esp32_plant_doctor/esp32_plant_doctor.ino) · [诊断网关](ai_gateway/README.md)

ESP32-S3 提供本地网页和 HTTP 接口，通过 UART 与 STM32 交换数据。没有开发板时，可在本目录运行 `node preview_server.js 8766`，访问 [本地预览](http://127.0.0.1:8766/)。此时读数、应答和诊断均由模拟服务生成。

![网页控制台，使用模拟数据](docs/assets/console-preview.webp)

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

## 烧录 ESP32-S3

用 Arduino IDE 打开 `esp32_plant_doctor/esp32_plant_doctor.ino`，选择对应的 ESP32-S3 开发板。工程已包含网页头文件。若修改了 `index.html`，先运行 `update_header.cmd` 同步页面，再编译烧录。部署前请修改示例网络配置，勿将个人凭据提交到仓库。

## 双向链路测试

> 当前仓库根目录是 `PlantHealthcare-IV` 本地控制工程。下列实机流程需要带遥测输出、`esp_*` 命令和应答处理的配套 STM32 固件（`PlantHealthcare-V`），本仓库尚未包含该版本。模拟预览不受影响。

ESP32-S3 使用 GPIO17（RX）、GPIO18（TX），串口为 115200、8N1。与 STM32 串口交叉连接 TX/RX 并共地。先确认 ESP32 收到 STM32 遥测数据，再测试控制指令。

| 步骤 | 数据流 | 核对内容 |
| --- | --- | --- |
| 1 | 网页 → ESP32 | 点击「测试通信」，`POST /api/control` 发送 `action=ping` |
| 2 | ESP32 → STM32 | 发送 `esp_ping <token>`，HTTP 响应返回本次请求的 `token` |
| 3 | STM32 → ESP32 | 返回 `@ACK,PING,<token>`，ESP32 记录应答状态 |
| 4 | ESP32 → 网页 | 网页轮询 `GET /api/status`，用 `ack_token` 匹配本次请求 |

HTTP 请求成功只表示 ESP32 已转发命令。普通控制操作还需检查 `ack_ok`。若收到 `503`，先检查遥测是否在线；若收到 `409`，检查当前模式是否允许该操作。

## 灌溉控制

- 自动模式：水泵继续由 STM32 的土壤湿度控制任务管理。
- 手动模式：网页可以执行“浇水 3 秒”和“立即停止”。
- ESP32 将单次浇水请求限制在 500 至 5,000 ms，配套 STM32 固件需独立执行超时停泵。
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
