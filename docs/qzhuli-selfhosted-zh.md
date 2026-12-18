# 自立设计：固件只对接我们自己的接口（去小智依赖）

> 指令（胡力峰，2026-12-18）：「我希望以后我们的固件，对接的是我们自己的接口，而不是小智的接口，即使小智这家公司倒闭了，我们的产品服务要依然可用。」
>
> 本文是现状审计 + 改造清单 + 验收方法。所有结论都来自本仓库代码，已标注出处。

## 1. 结论先行

**运行时已经基本自立，只差一个默认 URL；真正的风险在构建期——6 个组件挂在「小智作者个人命名空间」下，公司没了就拉不到包。**

所以「小智倒闭不影响我们」要拆成三件事分别解决：

| 层面 | 现状 | 风险 | 动作 |
|---|---|---|---|
| 运行时（已出厂设备） | 只有一个第三方地址：编译期默认 OTA URL | 低（改一行） | 默认值改成我们域名 |
| 构建期（以后出新固件） | 6 个 `78/*` 组件 + upstream 仓库 | **高** | vendor 化 + fork 自持 |
| 协议演进 | 跟随 upstream 版本 | 中 | 协议定名自持，不再跟上游走 |

## 2. 运行时依赖审计（已核实）

| 依赖 | 位置 | 现状 | 结论 |
|---|---|---|---|
| OTA 地址 | `main/Kconfig.projbuild:3-5`，默认 `https://api.tenclass.net/xiaozhi/ota/` | 运行时可被 NVS `wifi.ota_url` 覆盖（`main/ota.cc:92-99`）；NVS 无效才回落到编译默认 | 唯一需要改的运行时地址 |
| 回退逻辑 | `main/ota.cc:GetCheckVersionUrl()` | 只回落到**编译默认**，没有任何「再试上游」的分支 | 改成我们的地址后即彻底断开 |
| 语音通道 | WS/MQTT 端点 | 由 OTA 响应下发（`websocket.url` / `mqtt.endpoint`） | 服务端我们写，天然自控 |
| 激活 | OTA 地址后追加 `/activate`（`main/ota.cc:570`） | 同一个 base URL | 同上 |
| 埋点/遥测 | 全仓库 | 未发现任何上报到第三方的代码 | 无需处理 |
| 设备端搜索工具 | `main/mcp_tools.cc:126,154` | Firecrawl `api.firecrawl.dev`、Tavily `api.tavily.com`，用户自填 key，可关 | 默认关闭或换我们自己的搜索 MCP |
| 语音资源 | `main/assets/`、assets 分区 | 编译期烧入，不联网下载 | 无需处理（但品牌资源要换） |

**结论：运行时不依赖小智的任何服务。** 设备一旦连上我们的服务器，小智倒闭/域名失效都不会让已售设备停摆。

## 3. 构建期依赖审计（真正的风险）

`main/idf_component.yml` 里有 6 个以 `78/` 开头的组件，属于 upstream 作者（虾哥）的 ESP Component Registry 个人命名空间：

```
78/esp_lcd_nv3023      ==1.0.1
78/esp-wifi-connect    ~4.0.0
78/esp-ml307           ~3.8.3
78/uart-uhci           ^0.4.1
78/uart-eth-modem      ~0.7.2
78/xiaozhi-fonts       ~2.0.0
```

问题：

- 命名空间是个人账号，不是组织；账号注销 / 包下架 / 改名，新构建直接失败。
- 版本是区间（`^` / `~`），每次构建都可能拉到新版本，没有 lock 文件约束（仓库未构建过，`dependencies.lock` 不存在）。
- upstream 仓库 `78/xiaozhi-esp32` 本身也是个人仓库（MIT，允许 fork 自持）。

对照：`espressif/*`（乐鑫官方 LCD/音频组件）不属于小智风险面，可保留。

## 4. 改造清单

### P0 出厂前必须完成

1. **OTA 默认值换成我们自己的地址**：`CONFIG_OTA_URL` → 例如 `https://ota.qzhuli.com/xiaozhi/ota/`；确认没有任何地方再引用上游域名（`grep -r tenclass`）。
2. **6 个 `78/*` 组件 vendor 化**：fork 到公司 GitHub 组织，改成 git 依赖并 pin 精确版本：
   ```yaml
   78/esp-wifi-connect:
     git: https://github.com/shootdev/esp-wifi-connect.git
     version: <commit-or-tag>
   ```
   或直接把组件源码放进 `components/`（最彻底，构建不再联网）。提交 `dependencies.lock`。
3. **协议定名自持**：以现有 WS JSON 语义为基准，写成《Q助理 设备协议 v1》，服务端按我们的规范实现；以后协议变更由我们评审，不跟随 upstream。
4. **服务端全自建**：OTA / 激活 / WSS（后续可选 MQTT+UDP）/ 固件分发 / assets 托管，全部在我们域名下，见 `docs/qzhuli-integration-zh.md`。

### P1 首批量产前

5. **镜像签名**：当前 OTA 仅靠 TLS，无签名校验（`main/ota.cc` 只调 `esp_ota_write/end/set_boot_partition`）。量产前开 ESP-IDF Secure Boot v2（可选 flash 加密），OTA 只接受签名镜像。
6. **灰度与回滚**：双 OTA 分区已具备；补版本白名单、灰度批次、失败自动回滚判据。
7. **第三方搜索工具**：Firecrawl / Tavily 默认关闭，改由我们自己的 MCP 提供搜索。

### P2 治理

8. **分支策略**：`main` = 我们的产品分支；`upstream` 只读；同步只 cherry-pick 硬件/驱动修复，协议与网络层改动由我们自己评审。
9. **品牌与资源**：唤醒词、表情、字体（`78/xiaozhi-fonts`）、开机提示、README 全部换 Q助理 自有资源。
10. **法务**：保留 MIT 版权声明；「小智」商标与官方 assets（表情/音效/字体）的授权范围需确认，不能默认可用。

## 5. 验收：怎么证明「小智倒闭也不影响我们」

| 验收 | 方法 | 通过标准 |
|---|---|---|
| 断网 | 在测试环境把 `*.tenclass.net`、`*.xiaozhi.me` 全部 DNS 黑洞 | 配网 → 激活 → 对话 → 播报 → OTA 升级全流程正常 |
| 构建 | 干净机器构建，断掉 ESP Component Registry 访问（或 `IDF_COMPONENT_REGISTRY_URL` 指向私有镜像） | `idf.py build` 成功 |
| 上游冻结 | 删除 upstream remote，只保留我们的 fork | 仍能构建、发布固件、OTA 升级 |
| 协议 | 关闭 upstream 同步一个版本周期（如 1 个月） | 我们的服务端与固件仍按《Q助理 设备协议 v1》互操作 |

## 6. 建议排期

| 阶段 | 内容 | 工作量 |
|---|---|---|
| M0 | 改 OTA 默认值 + 6 个组件 vendor 化 + 提交 lock + 断网验收 | 1–2 天 |
| M1 | 自建 OTA / 激活 / WSS（与语音网关同期） | 与 `qzhuli-integration-zh.md` M1 合并 |
| M2 | 协议规范定稿 + 签名/灰度 | 量产前 |

> M0 不依赖任何外部凭据，可以立刻做，做完「小智倒闭」这条风险基本清零。
