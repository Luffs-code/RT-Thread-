# AI 植物医生诊断网关

网关运行在比赛电脑上。ESP32 只发送传感器数据，云端 API 密钥不会写入
ESP32 固件或手机网页。

## 本地模式启动

```powershell
node .\ai_gateway.js
```

未配置云端参数时，接口会明确返回 `source: local_rules`。

## 通义千问云端模式

先在[阿里云百炼控制台](https://bailian.console.aliyun.com/?tab=model#/api-key)
创建北京地域的 API Key。不要把 API Key 写入代码、截图或提交到 Git。

在 PowerShell 进入本目录后运行：

```powershell
.\start_qwen_gateway.ps1
```

不熟悉 PowerShell 时，直接双击 `start_gateway.cmd`。窗口会依次要求输入
控制台显示的 API Host 和 API Key；API Key 输入时不会显示任何字符。启动后
保持该窗口打开。

脚本会隐藏 API Key 输入，并默认使用 `qwen-plus`。未提供业务空间 ID 时使用
仍受官方支持的兼容端点：

```text
https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions
```

创建 API Key 后，弹窗会同时显示 `API Host`。推荐直接复制该地址启动：

```powershell
.\start_qwen_gateway.ps1 -ApiHost '控制台显示的API Host'
```

脚本接受控制台给出的工作空间域名、以 `/compatible-mode/v1` 结尾的基础地址，
以及以 `/chat/completions` 结尾的完整地址。省略 `https://` 时会自动补全；旧版本
生成的工作空间短路径 `/chat/completions` 也会自动修正。

若已在百炼控制台取得 Workspace ID，也可以通过它生成北京地域专属端点：

```powershell
.\start_qwen_gateway.ps1 -WorkspaceId '你的业务空间ID'
```

也可以通过 `-Model` 更换已开通的千问文本模型：

```powershell
.\start_qwen_gateway.ps1 -Model 'qwen-plus'
```

参考官方文档：

- [获取 API Key](https://help.aliyun.com/zh/model-studio/get-api-key)
- [OpenAI Chat 接口兼容](https://help.aliyun.com/zh/model-studio/compatibility-of-openai-with-dashscope)

## 接口

健康检查：

```text
GET http://电脑IP:8788/health
```

诊断请求：

```http
POST /api/diagnose
Content-Type: application/json

{"plant":"未指定植物","soil":35,"temp":26,"humidity":61,"lux":820}
```

环境变量 `AI_GATEWAY_TOKEN` 可选。配置后，客户端必须通过
`X-Gateway-Token` 请求头携带相同令牌。
