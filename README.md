# 基于 RT-Thread 的手势交互桌面氛围灯与植物养护一体化终端

**第九届全国大学生嵌入式芯片与系统设计竞赛 · RT-Thread 杯（2026）** · [获奖报道](https://m.sohu.com/a/1076360595_121956425)

一台能按需浇水、随环境光调节补光亮度的桌面终端。向上挥手，水泵停止，灯带切换到氛围模式；左右挥手选择灯效，向下挥手恢复自动养护。

**STM32F407ZG + RT-Thread** 在本地完成采集和控制，断网也能运行。**ESP32-S3** 提供可选的网页控制台，诊断网关根据环境数据给出养护建议，不直接控制水泵。

[控制算法](applications/Mycore/plant_control.c) · [线程配置](applications/Mycore/thread_manager.c) · [系统框图](system_function_block_diagram.md) · [网页扩展](esp32_web_console/README.md)

## 从采样到执行

```mermaid
flowchart LR
    S["土壤湿度 / 光照 / 温湿度"] --> A["独立采集线程"]
    A -->|最新样本| C["plantctl 控制线程"]
    G["PAJ7620U2 手势"] -->|切换模式| C
    G -->|翻页| T["串口屏"]
    A --> T
    C -->|湿度回差 + 计时| P["水泵"]
    C -->|PI 调光| L["补光灯"]
    C --> D["OLED 与状态灯带"]
```

### 怎样避免水泵反复启停？

[土壤采集线程](applications/Mycore/soildwet.c) 每 1,000 次 ADC 读数取一次均值，按探头标定值换算成土壤湿度百分比，再用一阶滤波平滑读数。首批数据就绪前，控制线程保持水泵关闭。

例如，将目标湿度设为 **40%**：

1. 读数低于 **35%** 才启泵，避免在目标值附近频繁开关。
2. 湿度达到 **40%** 或单次浇灌计时达到 **3 秒**，控制线程关闭水泵。
3. 若土壤仍偏干，先等待 **5 秒** 让水分渗透，再判断是否需要继续浇灌。休止期间若已达标，则提前解除休止。

### 怎样避免同一条光照数据被反复积分？

`plantctl` 每轮处理后延时 **100 ms**，[BH1750 采集线程](applications/Mycore/BH1750_app.c) 每轮读取后延时 **200 ms**。每份有效光照样本带有序号，只有新序号才触发一次 PI 计算，积分时间按两次更新间隔计算。

默认目标为 **500 lx**。误差绝对值小于 **30 lx** 时按零处理；输出饱和时抑制同向积分，调节过程中每次亮度变化不超过 **5 个百分点**。以上数值均为固件配置，不是实测精度或时序保证。

## 固件导读

从 [main.c](applications/main.c) 进入，先看外设初始化，再到 [thread_manager.c](applications/Mycore/thread_manager.c) 查看五个应用线程的创建、优先级和栈大小。串口屏的接收、记录和重绘线程由屏幕模块单独创建。

| 模块 | 关键实现 | 源码 |
| --- | --- | --- |
| 环境采集 | `solidwet`、`light`、`dht11` 分别采集土壤湿度、照度和空气温湿度 | [土壤](applications/Mycore/soildwet.c) · [光照](applications/Mycore/BH1750_app.c) · [温湿度](applications/Mycore/dht11_app.c) |
| 模式切换 | `gesture` 根据当前模式将左右手势映射为屏幕翻页或灯效切换 | [手势识别](applications/Mycore/paj7620u2.c) |
| 养护控制 | `plantctl` 读取最新样本，执行 `update_pump()` 和 `grow_light_update()`，更新 OLED | [控制循环](applications/Mycore/plant_control.c) |
| 人机交互 | UART 接收回调释放信号量，线程解析数据；互斥量分别保护显示数据和串口发送 | [串口屏](applications/tjc_screen.c) |
| 灯光输出 | TIM3 两路 PWM 配合 DMA 驱动 WS2812 | [定时器](applications/Mycore/tim.c) · [灯带](applications/Mycore/ws2812.c) |

## 无硬件预览

安装 Node.js 后，在仓库根目录运行以下命令，无需安装第三方依赖：

```sh
node esp32_web_console/preview_server.js 8766
```

打开 [本地控制台](http://127.0.0.1:8766/)，选择「手动模式」尝试启停水泵，或切到「氛围模式」更换灯效。预览服务只在本机运行，传感器读数、设备应答和诊断结果均为模拟数据。

<details>
<summary>查看网页控制台截图（模拟数据）</summary>

![控制台展示环境数据、近期趋势、设备状态与模式切换](esp32_web_console/docs/assets/console-preview.webp)

</details>

## 硬件复现

1. 用 **RT-Thread Studio** 导入仓库根目录的[现有工程](.project)。[项目配置](.settings/projcfg.ini)为 STM32F407ZG、RT-Thread 4.0.3、GCC 和 ST-LINK。
2. 按下表核对外设。先断开水泵负载，编译、烧录后从 `uart1` 查看 `thread_manager` 启动日志，确认传感器和显示正常。
3. 按实际探头重新标定 `SOLIDWET_ADC_AIR` 和 `SOLIDWET_ADC_WET`。检查 PB1 的启停电平和计时，再接入水泵驱动电路，不要用 GPIO 直接驱动水泵。

| 外设 | 当前工程接口 |
| --- | --- |
| 土壤湿度探头 / 水泵驱动 | ADC1 通道 1 / PB1 高电平有效 |
| DHT11 / BH1750 | PC2 / I²C1 |
| PAJ7620U2 | 软件 I²C，PB10 为 SCL，PB11 为 SDA |
| 串口屏 / 控制台 | UART2，9,600 baud / UART1，PA9、PA10 |
| WS2812 | PA6、PA7，分别对应 TIM3 CH1、CH2 |

> **联网版本说明**：仓库包含 [ESP32-S3 固件](esp32_web_console/esp32_plant_doctor/esp32_plant_doctor.ino)和[可选诊断网关](esp32_web_console/ai_gateway/README.md)。当前公开的 STM32 工程提供本地养护和手势控制，未包含网页遥控所需的 `esp_*` 命令处理与 `@ACK` 应答。仅烧录这两个目录的工程，不能完成双向遥控。详见[串口联调说明](esp32_web_console/README.md)。
