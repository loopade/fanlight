# fanlight

给技嘉 **IT82950（USB 048D:8950，"RGB Fusion 2 USB"）** 主板灯控用的单文件命令行小工具：设一次颜色和亮度就退出。**不用装 GCC（技嘉控制中心）**，也没有常驻进程。

- 单文件纯 C（Win32 API），编译产物 **14.8 KB**
- 运行一次约 **61 ms**（其中 50 ms 是控制器协议要求的等待），峰值工作集约 5.9 MB，**之后 0 常驻内存**
- 直接读写在系统里枚举到的 HID 接口，不走 GCC、不走 OpenRGB

在 **GIGABYTE B860M D**（Win11 25H2）上实测，用来替代 GCC 的主板灯控。

**下载**：到 [Releases](../../releases/latest) 下载预编译的 `fanlight.exe`（x64，14.8 KB，只依赖系统自带的 `ucrtbase.dll`），或者按下面「编译」自己构建。

---

## 为什么需要它

| | GCC（技嘉控制中心） | fanlight |
|---|---|---|
| 安装体积 | 2.44 GB / 288 个文件 | 14.8 KB |
| 常驻进程 | `GCC.exe` + `GBT_DL_LIB.exe` + 2~3 个服务，私有提交合计约 **485 MB** | 无（跑完即退） |
| 能否让 Windows 动态光效接管 | — | — |

几件实测确认的事实：

- 这块板的灯控是 **IT82950**，固件 `0.0.0.5`，自报 `support_flags = 0x00`：
  - bit0 = 0：**不支持持久化/写 flash** → 关机断电后灯色不保留，开机需要重新下发；
  - bit1 = 0：**没有暴露 HID LampArray（Usage Page 0x59）** → Windows 动态光效里看不到主板，这是固件能力问题，与装没装 GCC 无关。
- 卸载/禁用 GCC 后，直接用 feature report 就能控制灯，说明灯控不在 GCC 手里做事。

---

## 用法

```
fanlight.exe                              # 默认：白色 #FFFFFF，亮度 32，zone 2,3
fanlight.exe -color FF0000 -bright 128    # 红色，亮度 128
fanlight.exe -off                         # 关灯
fanlight.exe -info                        # 打印控制器信息（型号/固件/support flags）
fanlight.exe -log                         # 额外把一行结果追加到日志
```

| 参数 | 默认 | 说明 |
|---|---|---|
| `-color HEX` | `FFFFFF` | RGB，6 位十六进制，可带 `#` |
| `-bright N` | `32` | 亮度字节 `0..255`。**实测：`0` = 灭，`8` ≈ 3%，`32` ≈ 12%，`255` = 100%** |
| `-zones a,b` | `2,3` | zone 索引，见下表 |
| `-off` | — | 关灯（等价于 `-color 000000 -bright 0`） |
| `-info` | — | 只读查询控制器信息 |
| `-log` | — | 追加到 `%LOCALAPPDATA%\FanLight\fanlight.log` |

**zone 对照（B860M D）**

| zone | 效果寄存器 | mask | 对应 |
|---|---|---|---|
| 2 | `0x22` | `0x04` | ARGB_V2_1（第一个 5V 3-pin ARGB 针脚） |
| 3 | `0x23` | `0x08` | ARGB_V2_2（第二个 5V 3-pin ARGB 针脚） |

> 其他 IT82950 主板（B860M E/H/K、H810M、Z890M GAMING X…）在 OpenRGB 里同样是 `it8950_1_device` 两路 ARGB 布局，大概率也是 zone 2/3；其他 IT57xx 控制器（IT5711/IT5702）zone 索引不同（ARGB 头是 5–10），需要自行试。

---

## 编译

需要 **MSVC 生成工具**（Visual Studio 2022 Build Tools 的「使用 C++ 的桌面开发」或完整 VS；本机是 Build Tools 14.44）。

双击/运行 `build.bat` 即可（脚本用 `vswhere` 自动找 `vcvars64.bat`），或手动：

```
cl /nologo /O1 /Os /GS- /GR- /EHs-c- /Gy /Gw /GF /MD /DUNICODE /D_UNICODE ^
   fanlight.c /Fe:fanlight.exe /link /OPT:REF /OPT:ICF hid.lib setupapi.lib
```

没有第三方依赖，只用 `hid.lib` + `setupapi.lib` 和系统自带的 `ucrtbase.dll`。

编译产物 14,848 字节。仓库不存放 exe，构建好的二进制在 Releases 里。

---

## 安装为开机自动执行

**方式 A：登录时运行（推荐，无需管理员）**

```bat
mkdir "%LOCALAPPDATA%\FanLight" 2>nul
copy fanlight.exe "%LOCALAPPDATA%\FanLight\"
reg add "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v FanLight /t REG_SZ ^
    /d "\"%LOCALAPPDATA%\FanLight\fanlight.exe\" -log" /f
```

**方式 B：开机即亮，早于登录界面（需管理员）**

```bat
schtasks /Create /TN "FanLightBoot" ^
    /TR "\"C:\Users\<你>\AppData\Local\FanLight\fanlight.exe\"" ^
    /SC ONSTART /RU SYSTEM /RL HIGHEST /F
```

A、B 可以同时装：B 让开机阶段的灯尽快变白，A 作为兜底（万一开机瞬间 HID 还没枚举出来）。两者都不会留下常驻进程。

> 因为控制器不支持持久化，**断电后灯色一定丢**，必须靠上面任一方式在每次开机/登录时重设一次。实测在 B860M D 上：登录后 0.2 秒内灯变白微亮，POST 阶段（装了方式 B 后）也是白色。

---

## 用 fanlight 取代 GCC 的完整步骤

1. 先用 `fanlight.exe` 试一个显眼的颜色（例如 `-color 00FF00`），确认灯真的变色、zone 选对了；
2. 从 GCC 托盘图标退出，并结束残留进程（管理员终端）：
   ```bat
   taskkill /F /IM GCC.exe
   taskkill /F /IM GBT_DL_LIB.exe
   ```
3. 禁用 GCC 的登录计划任务（管理员）：
   ```bat
   schtasks /Change /TN "\GCC" /DISABLE
   ```
4. 把 GCC 的三个相关服务改成手动并停止（管理员）：
   ```bat
   sc stop GigabyteUpdateService
   sc config GigabyteUpdateService start= demand
   sc config EasyTuneEngineService start= demand
   sc config GBTECService start= demand
   ```
   > 注意：`EasyTuneEngineService` 同时负责 GCC 里的风扇曲线，停掉后风扇回到 BIOS Smart Fan 6 的曲线。
5. 按上面「安装为开机自动执行」装 A（和 B）；
6. 重启验证。

**回滚到 GCC**（管理员）：

```bat
schtasks /Change /TN "\GCC" /ENABLE
schtasks /Delete /TN "FanLightBoot" /F
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v FanLight /f
sc config GigabyteUpdateService start= auto
sc config EasyTuneEngineService start= auto
sc config GBTECService start= auto
```

---

## 实现说明（协议速查）

传输：`\\?\HID#VID_048D&PID_8950&Col02#...#{4d1e55b2-...}`，HID feature report，**64 字节，report id `0xCC`**，用 `HidD_SetFeature / HidD_GetFeature`。

```
CC 60 00                          # 请求 info 报告（先 SetFeature 再 GetFeature 读 64 字节）
CC 32 00                          # 每个 ARGB 头切到"硬件效果"模式（之后等 50ms）
CC 22 <mask:04 00 00 00> ...      # 效果包（zone 2 → 寄存器 0x22；zone 3 → 0x23）
    偏移 2:  zone mask，小端 u32 = 1<<zone
    偏移 11: 效果类型，1 = 静态
    偏移 12: 最大亮度 0..255
    偏移 14: COLOR0 = B, G, R, 0
CC 28 <mask:0C 00 00 00>          # apply，偏移 2 = 本次写入的 zone mask 之或（zone2|zone3 = 0x0C）
```

info 报告（`CC 60` 的回复）：`[4..7]` 固件版本、`[8..10]` 各头 LED 档位、`[11]` support flags（bit0 持久化 / bit1 LampArray）、`[12..40]` 产品串（本机 `IT82950-LED V0.0.0.5`）。

本板实际读到的值：`support_flags = 0x00`、product `IT82950-LED V0.0.0.5`、fw `0.0.0.5`、strip_detect 1。

参考（协议由 OpenRGB 社区逆向而来，这里按自己实测校对过）：

- OpenRGB `Controllers/GigabyteRGBFusion2USBController/`（`alt_argb_v2_1/2_zone` 的 idx = LED3/LED4，与这里 zone 2/3 一致）
- riglight `docs/fusion2-protocol.md`（协议整理）
- 本工具**不发** `0x47 / 0x5E / 0x33 / 0x34` 这些会写 flash/改持久化配置的命令（本板固件也不支持）

---

## 已知限制

- 只支持 **USB 048D:8950**（IT82950）；IT5711/IT5702 等其他 PID 需要改匹配串和 zone 映射。
- 只支持静态单色（`effect = 1`）。脉冲/呼吸/流星等效果本可以按同样格式下发，但未实现。
- 亮度 32 是实测在这个控制器上"微亮"的取值；不同灯珠/亮度区间可能不同，自行调 `-bright`。
- 控制器不持久化：断电后状态丢失，必须开机/登录时重设。

## License

MIT
