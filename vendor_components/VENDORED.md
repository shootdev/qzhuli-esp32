# vendor_components —— 固件不再依赖上游个人命名空间

2026-12-18 自立改造（胡力峰指令：「固件只对接我们自己的接口，即使小智这家公司倒闭，产品服务依然可用」）。

这 6 个组件原本在 `main/idf_component.yml` 里以 `78/*` 版本号依赖的形式从 ESP Component Registry
（upstream 作者个人命名空间）拉取。账号注销或包下架，新固件就构建不出来。现在源码固定在本目录，
`main/idf_component.yml` 改为 `path:` 依赖，构建不再访问该命名空间。

## 组件清单

| 组件 | 版本 | 上游 commit | 上游仓库 | 许可 | zip sha256（前 16 位） | 文件数 |
|---|---|---|---|---|---|---|
| `esp_lcd_nv3023` | 1.0.1 | `15dae9531b4fc031bcc12dea1ddfe02517ca7711` | https://github.com/MakerM0/esp_lcd_nv3023.git | Apache-2.0 | `bb89a0dcaca2ea6a` | 7 |
| `esp-wifi-connect` | 4.0.0 | `2b7f8926f3e357a5a52ad5cc95f39669710d63c7` | https://github.com/78/esp-wifi-connect | MIT | `bcdcc1dee9135065` | 27 |
| `esp-ml307` | 3.8.3 | `e05390b934c43eca1a4c5a6e7eacb2e99b91bd43` | https://github.com/78/esp-ml307 | Apache-2.0 | `6896fcd4598c61f1` | 64 |
| `uart-uhci` | 0.4.1 | `1c11d04cda80bea945ad14eb29a28ff34e2cbf28` | https://github.com/78/uart-uhci | Apache-2.0 | `7781040eb43f4f42` | 12 |
| `uart-eth-modem` | 0.7.2 | `f34953c9090ce934351143e00d49261a602c3c52` | https://github.com/78/uart-eth-modem | Apache-2.0 | `6197e383b78d65a6` | 21 |
| `xiaozhi-fonts` | 2.0.0 | `d45dbc64052d57048f20ab1770074172ce9eb53b` | https://github.com/78/noto-fonts | Apache-2.0 | `c0037519e1a0d014` | 103 |

## 对本目录源码做过的修改

只有两处，都是为了切断组件之间对 `78/uart-uhci` 的 registry 依赖：

1. `esp-ml307/idf_component.yml`：`78/uart-uhci` 由 `version: ^0.4.1` 改为 `path: ../uart-uhci`。
2. `uart-eth-modem/idf_component.yml`：`78/uart-uhci: ^0.4.1` 改为 `path: ../uart-uhci`。

其余源码与上游发布包逐字节一致（校验和见上表）。`repository:` / `url:` 字段保留上游地址，仅作溯源，不作为构建来源。

## 升级方式

1. 从 `https://components-file.espressif.com/components/78/<name>/<version>/78__<name>-v<version>.zip` 取新版本；
2. 覆盖本目录对应子目录；
3. 重新应用上面两处 `path:` 修改（上游每次发布会覆盖 manifest）；
4. 更新本表与 `main/idf_component.yml` 注释；
5. 构建一次，提交新的 `dependencies.lock`。

## 尚未验证 / 待办

- 本机没有 ESP-IDF 环境，**这套改动未编译验证**。请在 ESP-IDF release/v6.1 下执行 `idf.py set-target esp32s3` + `idf.py build` 确认。
- 若 `path:` 依赖在当前 IDF 版本不被支持，回退方案：把本目录加入顶层 `CMakeLists.txt` 的 `EXTRA_COMPONENT_DIRS`，并在 `main/CMakeLists.txt` 的 REQUIRES 中显式列出需要头文件的组件。
- `dependencies.lock` 需要在真实构建后生成并提交（本机无 IDF，无法生成）。
- `espressif/*`、`waveshare/*`、`m5stack/*` 等其他命名空间不属于本次「去小智」范围，仍从 Registry 拉取。

_生成时间：2026-12-18 ，生成者：Cindy_
