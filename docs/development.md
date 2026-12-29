# 构建与测试

[返回首页](../README.md) · [使用指南](guide.md) · [验证记录](VALIDATION.md)

## 构建

在 Windows 上准备 LLVM-MinGW，并将其 `bin` 目录加入 `PATH`。

在仓库根目录打开 PowerShell。以下路径适用于整理后的 `main` 分支。

```powershell
.\native\build.ps1
.\native\build\component-test.exe
.\native\build\limit-test.exe
```

第一条命令生成 `native/build/KOOK-Voice-Enhancer.exe` 和测试程序。可加 `-Toolchain` 指定 LLVM-MinGW 的 `bin` 目录。后两条命令分别检查重连与曲线计算、助力等级与码率提示，无需运行 KOOK。

## 目录与文件

### 程序源码

| 路径 | 用途 |
| --- | --- |
| [`src/ui/ui.c`](../src/ui/ui.c) | Windows 主界面和用户操作 |
| [`src/ui/boost_reader.c`](../src/ui/boost_reader.c) | 通过 Windows UI Automation 读取 KOOK 当前选中服务器的助力等级 |
| [`src/ui/boost_panel.c`](../src/ui/boost_panel.c)、[`src/ui/boost_panel.h`](../src/ui/boost_panel.h) | 自动检测、手选等级、频道上限和应用前复核 |
| [`src/ui/limit.h`](../src/ui/limit.h) | 等级解析、官方音质上限、参考值和确认条件 |
| [`src/ui/chart.c`](../src/ui/chart.c)、[`src/ui/chart.h`](../src/ui/chart.h) | 实际编码输出曲线和峰谷值显示 |
| [`src/client/host.c`](../src/client/host.c)、[`src/client/host.h`](../src/client/host.h) | 客户端连接和控制模块管理 |
| [`src/client/locator.c`](../src/client/locator.c)、[`src/client/locator.h`](../src/client/locator.h) | KOOK 自动定位和路径查找 |
| [`src/client/connection.h`](../src/client/connection.h) | 客户端连接相关定义 |
| [`src/audio/agent.c`](../src/audio/agent.c) | 当前语音连接的码率控制、声道切换和编码输出统计 |
| [`src/audio/features.c`](../src/audio/features.c)、[`src/audio/features.h`](../src/audio/features.h) | 音频引擎识别、函数和字段位置提取 |
| [`src/protocol.h`](../src/protocol.h) | 界面端与控制模块共用的通信协议 |

### 构建、资源与诊断

| 路径 | 用途 |
| --- | --- |
| [`native/build.ps1`](../native/build.ps1) | PowerShell 构建脚本 |
| [`native/app.rc`](../native/app.rc) | Windows 程序资源 |
| [`native/diagnostic.ps1`](../native/diagnostic.ps1) | 连接诊断脚本 |
| [`native/KOOK-Diagnostic.bat`](../native/KOOK-Diagnostic.bat) | 诊断工具启动入口 |
| [`native/vendor`](../native/vendor) | 第三方依赖 |
| [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md) | 第三方组件声明 |
| [`docs/VALIDATION.md`](VALIDATION.md) | 验证条件、测试结果和适用范围 |

### 测试代码

| 路径 | 用途 |
| --- | --- |
| [`tests/offline/probe.c`](../tests/offline/probe.c) | 对引擎文件进行离线识别检查 |
| [`tests/offline/component_test.c`](../tests/offline/component_test.c) | 离线组件测试 |
| [`tests/offline/limit_test.c`](../tests/offline/limit_test.c) | 助力等级与码率参考值测试 |
| [`tests/offline/celt_test.c`](../tests/offline/celt_test.c) | CELT 编码目标、实际输出和恢复验证 |
| [`tests/integration/discovery_test.c`](../tests/integration/discovery_test.c) | 语音进程发现测试 |
| [`tests/integration/retry_ui_backend.c`](../tests/integration/retry_ui_backend.c) | 界面连接重试测试后端 |
| [`tests/fixtures/discovery_fixture.c`](../tests/fixtures/discovery_fixture.c) | 进程发现测试用模拟程序 |
| [`tests/fixtures/discovery_fixture_engine.c`](../tests/fixtures/discovery_fixture_engine.c) | 进程发现测试用模拟引擎 |
| [`tests/live/live_test.c`](../tests/live/live_test.c) | 涉及运行中 KOOK 音频进程的实机测试 |

## 测试范围

- `component-test.exe` 默认检查自动重试、并发连接保护和 30 秒曲线。额外传入 KOOK 的启动程序路径时，也检查路径识别。
- `limit-test.exe` 检查等级文本解析、Lv0–Lv6 映射、手填值取低和提示条件。此测试不读取真实 KOOK 窗口。
- `feature-probe.exe` 在引擎文件的内存副本上做兼容性检查。文件识别通过不代表已经在语音频道成功发送。
- `celt-test.exe` 需要真实引擎文件，在隔离进程里验证编码效果。它不属于上面的基础组件测试。
- **实机测试有副作用。** [实机用例](../tests/live/live_test.c)可能改变正在进行的通话。日常编译和离线测试无需运行它。

## 助力等级与频道设置

v1.1.4 试用版通过本机窗口读取 KOOK 界面当前所选服务器的等级。最小化时尝试后台读取，自动读数过期或冲突时不沿用旧等级。应用前复核自动读数，与手填频道上限取低。仅凭界面无法确认实际加入的语音频道及其精确设置。

增强器未接入 KOOK 账号授权。下表列出公开接口可提供的信息，供开发时参考。

| 需要的信息 | 官方接口公开的范围 |
| --- | --- |
| 服务器助力等级 | 用户通过 [OAuth2](https://developer.kookapp.cn/doc/oauth2) 授予 `get_user_guilds` 后，[服务器列表](https://developer.kookapp.cn/doc/http/guild)列有 `level`（等级）和 `boost_num`（助力数量）。可按所选服务器的等级查询[理论上限](guide.md#怎么选码率)。 |
| 当前语音频道 | [频道用户接口](https://developer.kookapp.cn/doc/http/channel-user)按服务器 ID 和用户 ID 查询。普通用户 OAuth2 的公开权限表未列出此查询。 |
| 频道实设码率 | [频道详情](https://developer.kookapp.cn/doc/http/channel)把 `voice_quality` 列为流畅、正常和高质量三个档位，未提供这些档位与精确 kbps 的对应关系。 |

只知道等级时，界面显示[官方音质上限](guide.md#怎么选码率)。只有有效手填值时使用该值。请求超过参考值或两项均未知时，程序会先询问是否继续。本机编码曲线和独立编码器测试无法验证服务器转发或对端收听情况。
