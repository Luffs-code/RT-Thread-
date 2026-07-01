# PlantHealthcare-IV 系统功能框图

```mermaid
flowchart LR
    subgraph Sensor["感知输入层"]
        Soil["土壤湿度传感器\nADC1 CH1"]
        DHT["DHT11\n温湿度"]
        Light["BH1750\n光照强度 I2C"]
        Gesture["PAJ7620U2\n手势识别 I2C"]
        TJCIn["陶晶驰串口屏输入\n页面/阈值/亮度"]
    end

    subgraph RTOS["RT-Thread 任务调度层"]
        Main["main 初始化\n屏幕/水泵/灯带/线程管理"]
        TM["thread_manager\n创建业务线程"]
        SoilTask["solidwet 线程\n采集土壤湿度"]
        DHTTask["dht11 线程\n采集温湿度"]
        LightTask["light 线程\n采集光照"]
        GestureTask["gesture 线程\n解析手势动作"]
        TJCTask["tjc_rx / tjc_rec / tjc_draw\n串口屏接收、记录、曲线刷新"]
        Ctrl["plantctl 控制线程\n模式判断 + 状态决策"]
    end

    subgraph Decision["核心控制逻辑"]
        Mode["模式切换\n自动养护 / 氛围灯"]
        State["植物状态判断\n缺水/严重缺水/高温/低温/弱光/正常"]
        PumpLogic["水泵控制\n低于目标湿度则浇水\n3s 运行 + 5s 休息"]
        LightPI["补光 PI 控制\n目标 500 lx\n20%-100% 渐变输出"]
        Effect["状态/氛围灯效\n呼吸/闪烁/流水/彩虹"]
    end

    subgraph Output["执行与显示层"]
        Pump["水泵\nPB1 GPIO"]
        WS1["WS2812 状态灯\nTIM3 CH1 PWM DMA"]
        WS2["WS2812 补光/氛围灯\nTIM3 CH2 PWM DMA"]
        OLED["OLED 状态显示"]
        TJCOut["陶晶驰串口屏\n实时数据 + 历史曲线"]
    end

    Main --> TM
    TM --> SoilTask
    TM --> DHTTask
    TM --> LightTask
    TM --> GestureTask
    TM --> Ctrl

    Soil --> SoilTask --> Ctrl
    DHT --> DHTTask --> Ctrl
    Light --> LightTask --> Ctrl
    Gesture --> GestureTask --> Mode
    TJCIn --> TJCTask --> Ctrl

    GestureTask --> TJCOut
    SoilTask --> TJCOut
    DHTTask --> TJCOut
    LightTask --> TJCOut

    Ctrl --> Mode
    Mode --> State
    State --> PumpLogic
    State --> LightPI
    State --> Effect

    PumpLogic --> Pump
    LightPI --> WS2
    Effect --> WS1
    Ctrl --> OLED
    TJCTask --> TJCOut
```

## 功能逻辑概括

系统基于 RT-Thread 多线程运行：各传感器线程周期采集环境数据并更新串口屏，`plantctl` 控制线程集中读取最新土壤湿度、温湿度、光照和用户设定值，判断植物状态后控制水泵、补光灯、状态灯和 OLED。手势模块负责在自动养护模式与氛围灯模式之间切换，也可控制串口屏页面或切换氛围灯效果。

