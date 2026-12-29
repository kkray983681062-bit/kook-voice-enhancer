<p align="center">
  <img src="docs/images/app-icon.png" width="84" height="84" alt="">
</p>

<h1 align="center">克克咪 · KOOK 语音增强</h1>

<p align="center">
  调整 KOOK 上行语音码率，切换单声道或双声道，查看最近 30 秒的实际编码输出。
</p>

<p align="center">
  <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/download/v1.1.4/KOOK-Voice-Enhancer.exe"><strong>下载 v1.1.4 试用版 · Windows x64</strong></a>
  &nbsp;·&nbsp; <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/tag/v1.1.4">试用版发布页</a>
  &nbsp;·&nbsp; <a href="CHANGELOG.md">更新日志</a>
  &nbsp;·&nbsp; <a href="docs/guide.md">使用指南</a>
  &nbsp;·&nbsp; <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/issues">问题反馈</a>
</p>

<p align="center">
  <a href="https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/download/v1.1.3/KOOK-Voice-Enhancer.exe">下载稳定版 v1.1.3</a>
</p>

> **先核对语音所在的服务器。** v1.1.4 自动识别 KOOK 界面当前选中的服务器助力等级，所选服务器可能和你正在通话的服务器不同。最小化后会尝试后台读取，读不到、读数失效或等级冲突时可点「重检」或手选等级。
>
> 频道上限可手填，增强器取它与[官方音质上限](https://help.kook-app.cn/f0fa/c59e)中的较低值作参考。应用前会复核自动读数，超出参考值或没有参考值时由你决定是否继续。对方能否听见仍需通话确认。

<p align="center">
  <img src="docs/images/app-preview.png" width="480" alt="模拟选中 Lv2 服务器，请求 300 kbps 时提示高于 192 kbps 参考值">
  <br>
  <sub>v1.1.4 试用版 · 模拟数据演示请求码率高于参考值时的提示</sub>
</p>

## 快速上手

1. **先试原设置。** 进入 KOOK 语音频道，选中该频道所在的服务器。运行 `KOOK-Voice-Enhancer.exe`，点「读取当前」记下原值。
2. **核对「服务器助力」。** 确认频道实际设置后可填入「频道上限（选填）」。不清楚时留空，先保留原码率。
3. **调整并试听。** 按[码率选择指南](docs/guide.md#怎么选码率)输入 6–320 kbps 的整数，点「应用码率」，请同伴确认声音。用预设切换声道时，按提示重新进入频道。

[调高后别人听不见我](docs/guide.md#调高后别人听不见我) · [试用与反馈](docs/guide.md#试用与反馈)

## 常用操作

| 想做什么 | 怎么操作 |
| --- | --- |
| 保持当前码率 | 先勾选「应用后保持目标」，再应用码率。重连后需重新应用。 |
| 查看本机编码码率 | 顶部数字显示本机输出，曲线和峰谷值覆盖最近 30 秒。对方收到的码率可能不同。 |
| 恢复原码率 | 点「恢复本次原值」，恢复本次连接首次应用前的码率并关闭保持，声道数不变。 |
| 排查连接问题 | 查看[常见错误和处理方法](docs/guide.md#连不上-kook)，或[下载连接诊断 BAT](https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/download/v1.1.4/KOOK-Diagnostic.bat)。 |

## 兼容与开发

需要 x64 Windows 和 64 位 KOOK。v1.1.4 试用版（2026-12-29）为单文件 EXE（343,552 字节），无需安装。Windows 属性中的「文件版本」和「产品版本」均为 `1.1.4`。下载后可用 [SHA-256 校验清单](https://github.com/kkray983681062-bit/kook-voice-enhancer/releases/download/v1.1.4/SHA256SUMS.txt) 核对文件。

KOOK `0.114.4.3490` 前台选中 Lv0 服务器时，5 次识别均正确。其他等级、最小化和托盘仅做离线模拟。`0.113.3` 和 `0.114.4` 的音频组件仅做离线适配检查，尚未验证对端收听效果。

[维护入口 · 源码、构建与自测](docs/development.md) · [发布包与源码](docs/VALIDATION.md#发布包与源码) · [验证记录](docs/VALIDATION.md) · [全部版本](https://github.com/kkray983681062-bit/kook-voice-enhancer/releases)

本工具通过本机 KOOK 进程调整当前连接，不修改安装文件，不录音或保存音频。个人项目，与 KOOK 官方无关联。
