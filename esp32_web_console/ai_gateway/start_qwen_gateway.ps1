param(
    [string]$WorkspaceId = "",
    [string]$ApiHost = "",
    [string]$Model = "qwen-plus"
)

$ErrorActionPreference = "Stop"
$nodeCommand = Get-Command node -ErrorAction Stop
$nodePath = $nodeCommand.Source

if (-not $ApiHost -and -not $WorkspaceId) {
    $ApiHost = Read-Host "请输入创建 Key 时显示的 API Host（直接回车使用兼容端点）"
}

$secureKey = Read-Host "请输入阿里云百炼 API Key（输入内容不会显示）" -AsSecureString
$keyPointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secureKey)

try {
    $env:DASHSCOPE_API_KEY = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($keyPointer)
    $env:AI_MODEL = $Model

    if ($ApiHost) {
        $normalizedHost = $ApiHost.Trim().TrimEnd('/')
        if ($normalizedHost -notmatch '^https?://') {
            $normalizedHost = "https://$normalizedHost"
        }

        if ($normalizedHost -match '\.maas\.aliyuncs\.com/chat/completions$') {
            # Repair the short workspace path accepted by earlier script versions.
            $env:AI_CHAT_URL = $normalizedHost -replace '/chat/completions$', '/compatible-mode/v1/chat/completions'
        } elseif ($normalizedHost.EndsWith('/compatible-mode/v1')) {
            $env:AI_CHAT_URL = "$normalizedHost/chat/completions"
        } elseif ($normalizedHost.EndsWith('/chat/completions')) {
            $env:AI_CHAT_URL = $normalizedHost
        } elseif ($normalizedHost -match '\.maas\.aliyuncs\.com$') {
            $env:AI_CHAT_URL = "$normalizedHost/compatible-mode/v1/chat/completions"
        } else {
            $env:AI_CHAT_URL = "$normalizedHost/chat/completions"
        }
        Remove-Item Env:DASHSCOPE_WORKSPACE_ID -ErrorAction SilentlyContinue
    } elseif ($WorkspaceId) {
        $env:DASHSCOPE_WORKSPACE_ID = $WorkspaceId
        Remove-Item Env:AI_CHAT_URL -ErrorAction SilentlyContinue
    } else {
        Remove-Item Env:DASHSCOPE_WORKSPACE_ID -ErrorAction SilentlyContinue
        Remove-Item Env:AI_CHAT_URL -ErrorAction SilentlyContinue
    }

    Write-Host "正在启动 AI 植物医生网关..."
    Write-Host "模型: $Model"
    if ($env:AI_CHAT_URL) {
        Write-Host "云端接口: $env:AI_CHAT_URL"
    } elseif ($env:DASHSCOPE_WORKSPACE_ID) {
        Write-Host "云端接口: https://$env:DASHSCOPE_WORKSPACE_ID.cn-beijing.maas.aliyuncs.com/compatible-mode/v1/chat/completions"
    } else {
        Write-Host "云端接口: https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions"
    }
    Write-Host "健康检查: http://127.0.0.1:8788/health"
    & $nodePath "$PSScriptRoot\ai_gateway.js"
} finally {
    Remove-Item Env:DASHSCOPE_API_KEY -ErrorAction SilentlyContinue
    Remove-Item Env:AI_MODEL -ErrorAction SilentlyContinue
    Remove-Item Env:DASHSCOPE_WORKSPACE_ID -ErrorAction SilentlyContinue
    Remove-Item Env:AI_CHAT_URL -ErrorAction SilentlyContinue
    [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($keyPointer)
}
