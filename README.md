<p align="center">
  <img src="docs/images/app-icon.png" width="84" height="84" alt="">
</p>

<h1 align="center">克克咪 · KOOK 语音增强</h1>

<p align="center">
  调整 KOOK 上行语音码率，切换单声道或双声道，查看最近 30 秒的实际编码输出。
</p>

<p align="center">
  <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/latest/download/KOOK-Voice-Enhancer.exe"><strong>下载 Windows x64 版</strong></a>
  &nbsp;·&nbsp; <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/latest">发布页</a>
  &nbsp;·&nbsp; <a href="CHANGELOG.md">更新日志</a>
  &nbsp;·&nbsp; <a href="docs/guide.md">使用指南</a>
  &nbsp;·&nbsp; <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/issues">问题反馈</a>
</p>

> **先看频道上限，再选目标码率。** [KOOK 官方说明](https://help.kook-app.cn/f0fa/c59e)中，Lv2 服务器最多可设置 192 kbps。频道实际设置可能更低。增强器不会自动读取上限，两个预设会直接请求 300 或 320 kbps。
>
> [按助力等级选码率](docs/guide.md#怎么选码率) · [调高后别人听不见我](docs/guide.md#调高后别人听不见我)

<p align="center">
  <img src="docs/images/app-preview.png" width="480" alt="KOOK 语音增强主界面，显示实际编码输出曲线、当前配置和声道设置">
  <br>
  <sub>v1.1.3 界面预览 · 使用模拟数据</sub>
</p>

## 快速上手

1. **打开 KOOK 并进入语音频道。** 运行下载的 `KOOK-Voice-Enhancer.exe`，无需安装。
2. **点「读取当前」记下原值。** 先向管理员确认当前语音频道的音质设置。上限未知时，先保留原码率。
3. **调整码率并试听。** 在「请求码率」输入不超过频道上限的整数（6–320 kbps），点「应用码率」，再请对方确认声音。选预设切换声道时，按提示重新进入频道。

## 常用操作

| 想做什么 | 怎么操作 |
| --- | --- |
| 保持当前码率 | 先勾选「应用后保持目标」，再应用码率。重连后需重新应用。 |
| 查看实际编码输出 | 顶部数字和曲线显示最近 30 秒的实际输出及峰谷值，对方收到的码率可能不同。 |
| 恢复原码率 | 点「恢复本次原值」，恢复本次连接首次应用前的码率并关闭保持，声道数不变。 |
| 排查连接问题 | 查看[常见错误和处理方法](docs/guide.md#连不上-kook)，或[下载连接诊断 BAT](https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/latest/download/KOOK-Diagnostic.bat)。 |

## 兼容与开发

支持 x64 Windows 和 64 位 KOOK，Intel、AMD 处理器均可使用。当前版本 [v1.1.3](https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/tag/v1.1.3) 是单文件程序，约 0.32 MB。

KOOK `0.113.0.3387` 和 `0.113.3.3429` 的音频引擎已通过离线识别检查。这两个版本的实际通话和接收端表现尚未验证。

[验证记录](docs/VALIDATION.md) · [源码构建与测试](docs/development.md) · [全部版本](https://github.com/kkray983681062-bit/kook-voice-enhancer/releases)

本工具通过本机 KOOK 进程调整当前连接，不修改安装文件，不录音或保存音频。个人项目，与 KOOK 官方无关联。
