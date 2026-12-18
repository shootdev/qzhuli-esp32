# Q助理 硬件端接入方案（qzhuli-esp32 × Q助理）

> 状态：调研稿（Cindy，2026-12-18）。本仓库为 `78/xiaozhi-esp32` 的 fork（MIT），当前代码未改动。
> 本文只写已从固件代码、Q助理 PHP 文档/代码中核实过的事实；未核实项统一列在「待确认」。

## 1. 结论

Q助理 不需要重写语音栈，需要的是一个**协议网关**：

```
ESP32 固件 ──(小智协议: OTA + WSS + Opus)──> qzhuli-voice-gateway
                                                    │
                          ┌─────────────────────────┼───────────────────────────┐
                          ▼                         ▼                           ▼
                   Q助理 ASR/TTS (PHP)        Q助理 IM 会话              助理自动回复(IM 内)
                   /agent/audio_to_text      push_message              （既有能力）
                   /agent/get_alibaba_cloud_token
```

网关只做三件翻译：①小智协议 ↔ ②Q助理 HTTP 接口 ↔ ③音频格式（Opus ↔ PCM/WAV ↔ OGG）。

## 2. 固件侧现状（已核实）

| 项 | 事实 | 出处 |
|---|---|---|
| 服务端地址 | 默认 `https://api.tenclass.net/xiaozhi/ota/`，Kconfig 可改，也可由 NVS `wifi.ota_url` 覆盖 | `main/Kconfig.projbuild:3` |
| 引导流程 | `POST /xiaozhi/ota/` 拿连接配置 → 可选 `/xiaozhi/ota/activate` 激活 → 连 WS 或 MQTT | `docs/ota_zh.md` |
| 音频通道 | WebSocket `wss://<host>/xiaozhi/v1/`，上行 16 kHz Opus 60 ms 帧，下行 TTS Opus | `docs/websocket_zh.md` |
| 消息类型 | `hello` / `listen`(start·stop·detect) / `abort` / `stt` / `llm` / `tts`(start·sentence_start·stop) / `mcp` / `notify` / `system` / `custom` | 同上 |
| 硬件能力 | 171 个固件变体、138 个板卡目录；ESP32 / C3 / C5 / C6 / S3 / P4 | `README.md` |
| 设备端 MCP | 音量、屏幕亮度、主题、拍照、设备状态、Firecrawl 搜索 | `main/mcp_tools.cc` |
| 单向播报 | `{"type":"notify","audio_url":...,"subtitles":[...]}`，设备空闲时直接播，不开麦 | `docs/notify.md` |
| 动态字库 | `glyph_push` 扩展，可显示设备字库外的字 | `docs/glyph-push_zh.md` |

三个可复用的现成能力，是接入 Q助理 的关键：**notify（主动播报）**、**glyph_push（中文显示补齐）**、**MCP（云端调设备）**。

## 3. Q助理 侧可复用的接口（已核实）

| 能力 | 接口 | 备注 |
|---|---|---|
| 语音转文本 | `POST /agent/audio_to_text` → `GET /agent/get_file_trans_result` | 任务式：文件先上传（七牛），再提交、轮询。带业务纠错链路 |
| TTS 凭证 | `GET /agent/get_alibaba_cloud_token` | 阿里云 NLS token，CosyVoice 可用 |
| 音色列表 | `GET /agent/list_voice_timbres`、`GET /agent/get_voice_name` | 克隆音色形如 `cosyvoice-v2-qzhuli-xxx`；**硬件端不使用**（见 4.4） |
| 音色克隆 | `POST /agent/copy_voice_timbre` | 手机端既有能力，属现有产品，不在本项目范围 |
| 上传语音 | `POST /agent/upload_voice` | `file_link` + `agent_id` |
| 发消息 | `/user/push_message_2_self_chat`、`_2_friend_chat`、`_2_group_chat`、`/office/push_message_4_office` | 仅 0 文本 / 9 卡片 / 11 系统（`app/Constants.php:371`） |
| 机器人发消息 | `POST /open/webhook/message/push` | Bearer token，可发个人/群会话 |
| 设备凭证 | `POST /api/middleware_api/token` | 按 uid/conv_id 签发长期会话 token |
| AI 只读接口 | `GET /api/assistant_read/catalog` | 277 条接口的接入状态清单 |
| 语音消息模型 | IM `MsgType.Voice = 2`，消息体带 `voice{code,file_link,text}` | `Qzhuli/im/src/main/protobuf/msg.proto`、`doc/user.md` |

**关键判断**：Q助理 本来就按「用户 ↔ 助理」会话设计，语音消息天生带「录音 + 识别文本」两个字段。设备不是新物种，是**这条会话的第三个端**（手机 / PC / Obsidian 之后）。绑定即「把设备 cid 挂到一个 uid 的一个渠道」，不用另建设备账号体系。

## 4. 三种结合形态

### A. 语音对讲 / 语音工牌（设备 = IM 的第三个端）

- 按住说话 → 网关转 WAV → 上传 → `/agent/audio_to_text` → 文本 + 录音 → 作为 Voice 消息进指定会话（车间群 / 项目群 / 与助理自会话）。
- 手机端发文字或语音 → 网关转 TTS → 设备播报（或 `notify` 单向播）。
- 场景：车间、仓库、外勤、会议记录、不方便掏手机的岗位。
- 成本：低。非实时 ASR 够用。**最贴「开源版飞书」定位。**

### B. 助理分身（设备 = 助理的耳朵和嘴）

- 唤醒即对话，语音只给用户自己听，统一默认女声（见 4.4），能调待办 / 日历 / 消息 / QFlow。
- 差异化最强：别人卖玩具，我们卖「你助理的化身」。
- 成本：中高。必须流式 ASR/LLM/TTS；`/agent/audio_to_text` 的异步链路撑不住实时，需要流式 ASR（讯飞/豆包/阿里实时）+ 流式 CosyVoice。

### C. 桌面播报终端（设备 = 通知屏）

- Q助理 侧主动发 `notify`：新消息、待办、日报、审批提醒，工位上播报 + 屏幕显示。
- 协议现成，一周可出效果；还能用 `glyph_push` 补中文显示。
- 成本：最低。可以独立上线，不依赖对话链路。

**建议次序：C 先出效果 → A 打通语音消息闭环 → B 上实时对话。**

### 4.4 音色规则（2026-12-18 胡力峰口径）

- **硬件是给用户自己用的终端，不是对外发声设备。** 设备播的所有语音只有一个人听：用户本人。
- 因此硬件端音色**只有一路：默认女声**。不接克隆音色，不做音色路由。
- 克隆音色（`cosyvoice-v2-qzhuli-xxx`）与「群里听到的是我的声音」是 **Q助理 手机端 IM 的既有行为**，属于现有产品，不在本项目设计范围内，硬件不碰、也不替代。
- 设备往会话里发语音时，进的是用户本人的真实录音（A 形态 Voice 消息），本来就不需要 TTS 克隆。

## 5. 网关规格（`qzhuli-voice-gateway`）

### 5.1 对外接口（面向固件）

| 接口 | 职责 |
|---|---|
| `POST /xiaozhi/ota/` | 校验 `Device-Id`/`Client-Id`，返回 `websocket.url` + `token`、`server_time`，可选返回 `activation` |
| `POST /xiaozhi/ota/activate` | 校验激活码，返回 `200` 已绑定 / `202` 待绑定 |
| `WSS /xiaozhi/v1/` | hello 握手；接收 Opus 上行；下发 `stt`/`tts`/`llm`/`notify`/`mcp` |
| `POST /internal/notify` | 给 Q助理 侧调用：按 uid 推一条语音播报（生成 OGG/Opus 后下发 `notify`） |

### 5.2 内部数据（建议最小集）

```
device(cid PK, board, mac, firmware, last_seen, bound_uid, conv_id, channel_tk, status)
device_session(device_cid, session_id, started_at, asr_chars, turns)
notify_log(id, uid, device_cid, text, audio_url, delivered_at)
```

`channel_tk` 存 `/api/middleware_api/token` 签发的会话 token，网关替设备签名所有 Q助理 请求（固件不持有任何 Q助理 密钥）。

### 5.3 绑定流程

1. 设备首启 → OTA 返回 `activation.code`（6 位）+ `challenge`，屏幕显示。
2. 用户在 Q助理 App 输入该码 → Q助理 后端调网关 `/internal/bind {code, uid, conv_id, agent_id}`。
3. 网关写 `device.bound_uid/conv_id`，并向该设备下发新 token（重连生效）。
4. 之后设备所有语音默认进该会话；联系人/群由 App 侧切换（下发 `custom` 消息或 MCP 工具）。

### 5.4 上游方案：不要从零写协议层

`xinnan-tech/xiaozhi-esp32-server`（Python，provider 插件化：VAD/ASR/LLM/TTS/MCP 全可替换，支持 WS + MQTT/UDP、声纹、知识库）可直接作底座，只写三个 Q助理 provider：

- `QzhuliASRProvider`：非实时走 `/agent/audio_to_text`，实时走流式 ASR。
- `QzhuliTTSProvider`：用 `/agent/get_alibaba_cloud_token` + 助理 `voice_name`，输出 PCM → Opus。
- `QzhuliDialogueProvider`：把识别文本投到会话（走 IM），或直连模型作为兜底。

## 6. 固件改动清单（都很小）

| 文件 / 位置 | 改动 |
|---|---|
| `main/Kconfig.projbuild` | `OTA_URL` 默认值改为 Q助理 网关 |
| `main/boards/**/config.h`、`docs/` | 新增一款板卡定义（`DECLARE_BOARD`），不动现有板卡引脚 |
| 配网门户 `main/boards/common/portal_settings.cc` | 品牌与提示文案换 Q助理 |
| 激活提示、开机提示音 | 换 Q助理 品牌资源（`main/assets/`） |
| `main/protocols/websocket_protocol.cc` | 确认 `notify`、`glyph_push` 在自有服务端下正常；补「对讲键」直发模式（可选 `custom` 消息） |
| `README*.md` | 改成本项目定位（当前仍是小智上游文案） |

固件不需要动：音频编解码、AEC、唤醒词、状态机、MCP 框架。

## 7. 待确认（需 IM / 服务端团队回答）

1. **IM `push_message` 是否接受 Voice 类型**：客户端有 `Voice = 2`，PHP 侧只映射 0/9/11，服务端是否支持语音消息投递需 IM 确认。这是 A 形态的硬前提。
2. **助理回复如何给到网关**：对话在 IM 的 protobuf 服务内，没有对外 chat API。需要 IM 开一个「会话消息订阅/回调」，或网关直连模型（则与 App 内助理的回答不一致）。
3. **`notify` 需要 OGG/Opus 单流**：Q助理 TTS 输出 mp3/wav，网关必须内置 ffmpeg 转码。
4. **设备渠道 tk**：`/api/middleware_api/token` 签发的是「长期会话渠道」token，是否允许设备渠道长期在线、并发上限是多少。
5. **ASR 延迟**：`/agent/audio_to_text` 任务式链路实测延迟未测，B 形态必须另用流式。

## 8. 里程碑建议

| 阶段 | 内容 | 验收 |
|---|---|---|
| M1（1 周） | 网关 OTA + WSS 握手 + 一段固定音频回放 | ESP32-S3 开发板连上自建网关，能听到固定 TTS |
| M2（1 周） | C 形态：Q助理 推 `notify` 到设备播报 | App 侧触发 → 3 秒内设备播报 + 屏幕出字 |
| M3（2 周） | A 形态：设备录音 → 会话出现 Voice 消息 → 手机能听能回 | 车间场景 10 轮对话，识别准确率与延迟可接受 |
| M4（3 周+） | B 形态：唤醒即对话，统一默认女声 | 首字延迟 < 1.5 s；确认设备不接克隆音色 |

> 硬件建议：先用 ESP32-S3-BOX-3（自带麦克风阵列 + AEC + 屏）或立创实战派 S3，避免面包板阶段浪费在硬件上。
