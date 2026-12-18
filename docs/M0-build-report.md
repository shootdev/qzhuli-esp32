# M0「自立改造」构建验证报告

- 报告日期：2026-12-18（CST）
- 仓库：`/Users/hulifeng/MyProject/qzhuli/qzhuli-esp32`（xiaozhi-esp32 fork）
- 结论：**编译通过**；6 个原 `78/*` 组件全部解析为**本地 path 依赖**；`managed_components/` 内**无** `78__*` 目录；`dependencies.lock` 已生成。
- 本次只改工作区，未执行 `git add/commit/push`。

## 1. 环境

| 项 | 值 |
|---|---|
| ESP-IDF 版本 | **v6.1.1**（`idf.py --version`），分支 `release/v6.1`，commit `f055aa28` |
| IDF 路径 | `/Users/hulifeng/esp/esp-idf`（shallow clone，已 `git submodule update --init --recursive`） |
| 编译器 | `xtensa-esp-elf-gcc (crosstool-NG esp-15.2.0_20251204) 15.2.0` |
| CMake / Ninja | 4.0.3（`~/.espressif/tools/cmake/4.0.3`）/ 1.12.1（`~/.espressif/tools/ninja/1.12.1`） |
| Python | 3.13.13（`~/.espressif/python_env/idf6.1_py3.13_env`） |
| esptool | v5.7.0 |
| 构建日期 | 2026-12-18 12:29–12:31 CST |

环境安装命令（实际执行顺序）：

```sh
cd /Users/hulifeng/esp/esp-idf
export PATH="/Users/hulifeng/.local/share/uv/python/cpython-3.13-macos-aarch64-none/bin:$PATH"
./install.sh esp32s3                      # 约 4.8 GB，含工具链
python3 tools/idf_tools.py install cmake ninja   # install.sh 默认不装（install: on_request）
git submodule update --init --recursive   # 首次被 180s 超时打断，导致 tlsf 空目录，见 §6
. ./export.sh                             # 每个 shell 都要 source（不要用管道，管道会丢环境）
```

注：`idf.py --version` 打印前有 `fatal: No names found, cannot describe anything.` +
`WARNING: Git version unavailable, reading from source`，属 shallow clone 无 tag 的正常现象，
版本号由 `tools/cmake/version.cmake` 得到（6.1.1），不影响构建。

## 2. 板卡与命令

- 板卡目录：`main/boards/bread-compact-wifi`（`target: esp32s3`，常见面包板 WiFi + SSD1306 128x32）
- 变体：`bread-compact-wifi`
- 完整命令（仓库 canonical 构建方式，`scripts/build.py` 正常工作，未退回 `idf.py build`）：

```sh
export PATH="/Users/hulifeng/.local/share/uv/python/cpython-3.13-macos-aarch64-none/bin:$PATH"
. /Users/hulifeng/esp/esp-idf/export.sh
cd /Users/hulifeng/MyProject/qzhuli/qzhuli-esp32
python3 scripts/build.py bread-compact-wifi --name bread-compact-wifi
```

生成的 sdkconfig 关键项（确认改动已编译进固件）：

```
CONFIG_IDF_TARGET="esp32s3"
CONFIG_BOARD_TYPE_BREAD_COMPACT_WIFI=y
CONFIG_OTA_URL="https://ota.qzhuli.com/device/ota/"      # build/config/sdkconfig.h 同值
```

## 3. 结果：编译通过

- `BUILD_EXIT=0`，ninja 共 **2421** 个构建步骤，耗时 **128 秒**（依赖解析/下载发生在上一轮
  reconfigure 阶段，累计墙钟约 4 分钟；`build/` 目录 387 MB）。
- `scripts/build.py` 结束后自动执行 `idf.py merge-bin`，合并镜像成功。

| 产物 | 大小 | 说明 |
|---|---|---|
| `build/xiaozhi.bin` | 2,532,832 B（0x26a5e0，≈2.42 MiB） | app 分区 0x3f0000（4,128,768 B），剩余 0x185a20（1,597,984 B，**39% free**） |
| `build/merged-binary.bin` | 8,949,709 B（≈8.54 MiB，0x888fcd） | 出厂合并烧写镜像（含 0x800000 处 assets） |
| `build/bootloader/bootloader.bin` | 16,624 B（0x40f0，49% free） | |

6 个 vendor 组件均产出静态库且被链接（不是"只是解析到但没编译"）：

```
libesp-wifi-connect.a   libesp-ml307.a        libuart-uhci.a
libuart-eth-modem.a     libesp_lcd_nv3023.a   libxiaozhi-fonts.a
（obj 数：wifi-connect 9 / ml307 21 / uhci 1 / eth-modem 5 / nv3023 1）
```

`build/project_description.json` 的 `build_components`（181 个）中，名字就是
`esp-wifi-connect`、`esp-ml307`、`uart-uhci`、`uart-eth-modem`、`esp_lcd_nv3023`、
`xiaozhi-fonts`，**没有** `78__` 前缀，说明 path 依赖的组件名回落为目录名，
`main/CMakeLists.txt:1327` 的 `find_component_by_pattern("xiaozhi-fonts")` 仍能命中字模组件
（日志有 `Copied: .../vendor_components/xiaozhi-fonts/cbin/font_noto_sans_common_14_1.bin`）。

## 4. `managed_components` 与 `dependencies.lock` 检查

`managed_components/` 共 67 个目录，全部是 registry 下载的公开组件（`espressif__*`、
`lvgl__lvgl`、`espressif2022__*` 等）。

- `ls managed_components | grep '^78__'` → **0 条**
- `find managed_components build -maxdepth 3 -name '78__*'` → **无结果**

即 6 个组件完全没有从 ESP Component Registry 的 `78/` 命名空间下载。

`dependencies.lock` 已生成（1148 行，33 KB），6 个组件的解析方式全部是 `type: local` +
`path: vendor_components/<name>`（注意：该文件被 `.gitignore:10` 忽略，不会进版本库，见 §7.3）：

| 依赖键 | 版本 | `source.type` | `source.path` |
|---|---|---|---|
| `78/esp_lcd_nv3023` | 1.0.1 | local | `vendor_components/esp_lcd_nv3023` |
| `78/esp-wifi-connect` | 4.0.0 | local | `vendor_components/esp-wifi-connect` |
| `78/esp-ml307` | 3.8.3 | local | `vendor_components/esp-ml307` |
| `78/uart-uhci` | 0.4.1 | local | `vendor_components/uart-uhci` |
| `78/uart-eth-modem` | 0.7.2 | local | `vendor_components/uart-eth-modem` |
| `78/xiaozhi-fonts` | 2.0.0 | local | `vendor_components/xiaozhi-fonts` |

组件管理器的解析日志（逐条印证）：

```
NOTE: [1/74] 78/esp-ml307 (3.8.3) (/…/vendor_components/esp-ml307)
NOTE: [2/74] 78/esp-wifi-connect (4.0.0) (/…/vendor_components/esp-wifi-connect)
NOTE: [3/74] 78/esp_lcd_nv3023 (1.0.1) (/…/vendor_components/esp_lcd_nv3023)
NOTE: [4/74] 78/uart-eth-modem (0.7.2) (/…/vendor_components/uart-eth-modem)
NOTE: [5/74] 78/uart-uhci (0.4.1) (/…/vendor_components/uart-uhci)
NOTE: [6/74] 78/xiaozhi-fonts (2.0.0) (/…/vendor_components/xiaozhi-fonts)
NOTE: Using component placed at …/vendor_components/<name> for dependency
```

`dependencies.lock` 的 `direct_dependencies` 里这 6 条仍是 `78/*` 这样的键名（键名保留了命名空间
前缀，但 source 是本地路径）；未改动 `main/idf_component.yml` 的依赖键。

## 5. 最终采用方案：`path:` 依赖（方案 A/B 均未启用）

ESP-IDF 6.1.1 的 component manager 原生支持 `idf_component.yml` 里的 `path:` 依赖，包括：

- 带 `rules: if: target not in [esp32]` 的条目（`78/uart-uhci`、`78/uart-eth-modem`）；
- 组件内部 manifest 指向同级目录的相对 path（`esp-ml307` / `uart-eth-modem` 里的
  `78/uart-uhci: path: ../uart-uhci`）。

所以**没有**改用备用方案（未加 `EXTRA_COMPONENT_DIRS`、未改 `main/CMakeLists.txt` 的
`PRIV_REQUIRES`），顶层 `CMakeLists.txt` 与 `main/CMakeLists.txt` 一行未动。
`vendor_components/` 不是 IDF 组件扫描目录，不会重复出组件。

额外收益：因为组件名回落为目录名（无 `78__` 前缀），后续若要写 `REQUIRES esp-wifi-connect`
也是常规写法。

## 6. 遇到的问题与处理

1. **`install.sh` 不装 cmake/ninja**
   `tools/tools.json` 里 `cmake`/`ninja` 是 `install: on_request`，`./install.sh esp32s3`
   只装了 gdb/xtensa/riscv32/ulp/openocd/rom-elfs/clangd。处理：
   `python3 tools/idf_tools.py install cmake ninja`（取推荐版 cmake 4.0.3 / ninja 1.12.1）。

2. **默认 `python3` 是 3.14，与 IDF 的 3.13 venv 不匹配**
   macOS 自带 3.9、Homebrew 是 3.14；`export.sh` 的 `detect_python.sh` 会挑 PATH 上第一个
   `python3`。处理：每个 shell 先把 uv 的
   `cpython-3.13-macos-aarch64-none/bin` 放到 PATH 最前，再 `. ./export.sh`
   （`idf6.1_py3.13_env` 才能对上）。

3. **`. ./export.sh | tail` 不生效**：管道让 export.sh 跑在子 shell，`idf.py: command not found`。
   改成 `. ./export.sh > /tmp/idf_export.log 2>&1`。

4. **首次构建 CMake 报错（已修复，非代码问题）**

   ```
   CMake Error at esp-idf/tools/cmake/component.cmake:321 (message):
     Include directory 'esp-idf/components/heap/tlsf/include' is not a directory.
   Call Stack: components/heap/CMakeLists.txt:69 (idf_component_register)
   ```

   原因：第一次 `git submodule update --init --recursive` 被 180s 超时打断，
   `components/heap/tlsf` 只留下 `.git` 文件、工作树为空，而 `git submodule status`
   仍显示"正常"。处理：`git submodule update --init --force --recursive components/heap/tlsf`，
   之后正常。教训：**被中断的 submodule update 不会报错，要检查目录是否为空**。

5. **未做的规避**：没有为了绕过问题去改 `main/idf_component.yml` 的依赖键、没有删
   `xtensa-esp-elf-gdb`/`openocd` 等无关工具、没有动业务代码。

## 7. 仍未解决的问题 / 待办

1. **只验证了一个 target**：`esp32s3 / bread-compact-wifi`。以下未编译验证：
   - `esp32`（`uart-uhci`、`uart-eth-modem` 的 `rules: target not in [esp32]` 会排除这两个组件，
     该分支逻辑本次未被真实触发）；
   - `esp32p4` / `esp32c5` / `esp32c6` / `esp32c31`（P4 侧 `esp_lcd_*`、`esp_video` 版本匹配
     `rules` 与 `matches` 未验证）；
   - 其它 s3 板卡的显示/摄像头组合（本次只编译了 SSD1306 OLED 路径，`lvgl`/`emote` 路径
     由公共源码覆盖但未逐板验证）。
2. **只做了编译验证，无硬件验证**：`bread-compact-wifi` 实机烧写、OTA 指向
   `https://ota.qzhuli.com/device/ota/` 的连通性、激活流程（`SetChatMessage` 新判断）
   都未上台架。编译通过不等于功能通过。
3. **`dependencies.lock` 被 `.gitignore` 忽略**：`.gitignore:10` 已经忽略
   `dependencies.lock`（同时忽略 `managed_components/`、`build/`、`sdkconfig`）。所以本次生成的
   lock **不会进版本库**，只留在工作区。若希望"构建可复现/锁定到本地 path 也能留痕"，需要老板
   决定：`git add -f dependencies.lock` 或改 `.gitignore`（本次未改动）。
4. **`vendor_components/` 未做「纯净性」复核**：各目录含 `tests/`、`CHANGELOG.md` 等上游文件，
   本次未核对是否引入测试专用依赖（当前 build 未用到，故未报错）。
5. **`VENDORED.md` 里的校验和未在本次重新逐项校验**（本次只验证构建可用）。
6. **shallow clone 的 IDF 无 tag**：`idf.py --version` 每次都会打印 `fatal: No names found`
   噪音；若要做可复现构建记录，建议改成 `git fetch --unshallow`（本次未改，避免多下 4 GB）。
7. **未提交**：`main/Kconfig.projbuild`、`main/display/emote_display.cc`、`main/idf_component.yml`、
   `vendor_components/`、`docs/qzhuli-integration-zh.md`、`docs/qzhuli-selfhosted-zh.md`、
   本报告，均在工作区未暂存，等人工提交。
