# kp20d-linux

[English Documentation](README.en.md)

> [!NOTE]
> 本项目（包含问题排查、源码实现、系统配置与文档）由 AI 辅助生成，使用前请按需审阅相关脚本与系统配置。

北通鲲鹏 20（BEITONG BTP-KP20D）手柄在 Linux 下的综合兼容性修复方案，覆盖 **USB 有线 XInput 模式**、**2.4G 接收器模式** 与 **Nintendo Switch (NS) 模式**，无需修改或重编译内核模块，可跨内核升级稳定使用。

## 解决的问题

| 连接模式 | USB VID:PID | 原始问题 | 本项目方案 |
| :--- | :--- | :--- | :--- |
| **USB 有线 XInput** | `20bc:5158` | 1. 未读取微软 `XUSB10` 描述符时会掉出 XInput 模式<br>2. Linux `xpad` 仅在用户态打开 `event*` 时才轮询 EP 1 IN，空闲约 4 秒后触发手柄固件看门狗，导致每 ~5 秒循环断连重枚举 | 1. udev 自动执行 `kp20d-init` 读取 `XUSB10` 描述符<br>2. udev + systemd 自动启动 `kp20d-keepalive@%k.service`，以只读非独占方式保持 `event*` 打开，持续轮询 EP 1 IN |
| **2.4G 接收器 (XInput)** | `20bc:5159` | 未读取微软 `XUSB10` 描述符时会掉出 XInput 模式；空闲时同样存在 `xpad` 停止轮询的问题 | udev 自动执行 `kp20d-init` 并拉起 `kp20d-keepalive@%k.service` |
| **2.4G 接收器 (HID)** | `20dd:5159` | `usbhid` 空闲停止轮询后触发 USB 重置 | `modprobe` 配置 `usbhid` `HID_QUIRK_ALWAYS_POLL` (`0x00000400`) |
| **NS 模式 (Switch)** | `057e:2009` | 1. 普通桌面用户缺少 `hidraw` / 体感 IMU 的访问权限<br>2. 出厂校准导致摇杆只映射到 evdev 轴范围的一半 | 1. udev 为 `hidraw` 和 `event*` 添加 `TAG+="uaccess"`<br>2. udev 自动执行 `kp20d-stick-range` 修正摇杆轴范围，同时保留原始事件和体感 IMU |

## 项目结构

```text
kp20d-linux/
├── Makefile                        # 编译、安装与卸载
├── src/
│   ├── kp20d-init.c                # 读取 Microsoft XUSB10 描述符，锁定 XInput 模式
│   ├── kp20d-keepalive.c           # 只读非独占保活 xpad event 设备，避免 4 秒断连
│   └── kp20d-stick-range           # 修正 NS 模式摇杆 evdev 范围
├── udev/
│   └── 71-beitong-kp20d.rules      # 自动初始化、保活拉起、uaccess 权限与摇杆修正规则
├── modprobe/
│   └── beitong-kp20d.conf          # 2.4G 接收器 usbhid ALWAYS_POLL quirk
├── systemd/
│   └── kp20d-keepalive@.service    # 按设备实例化的保活 systemd 模板服务
└── docs/
    └── samples/                    # 排查时采集的摇杆范围与陀螺仪采样数据
```

## 快速安装

### 依赖
- `gcc`、`make`
- `systemd` / `udev`
- `python3`（仅 NS 模式摇杆修正脚本需要）

### 编译与安装

```bash
git clone https://github.com/<your-username>/kp20d-linux.git
cd kp20d-linux
make
sudo make install
```

安装完成后：
1. **重新插拔**手柄 USB 线或 2.4G 接收器，使 udev 规则立即生效。
2. 如需使 `20dd:5159` 接收器的 `usbhid` quirk 生效，请**重启系统**（如果发行版将 `usbhid` 打包在 initramfs 中，如 Debian/Ubuntu，建议先执行 `sudo update-initramfs -u` 再重启）。

### 卸载

```bash
sudo make uninstall
```

## 验证方法

1. **检查 USB 设备稳定在线（设备号不再持续递增）**：
   ```bash
   lsusb | grep -iE '20bc:5158|20bc:5159|20dd:5159|057e:2009'
   ```
2. **检查 XInput 保活服务状态**：
   ```bash
   systemctl status 'kp20d-keepalive@*.service'
   ```
   正常情况下会显示 `active (running)`，内存占用约 ~200 KB、空闲 CPU 占用为 0；拔掉手柄后服务会自动干净退出为 `inactive (dead)`。
3. **测试按键、摇杆与震动**：
   可使用 `evtest`、`jstest-gtk`、`sdl2-jstest` 或 Steam 控制器测试。`kp20d-keepalive` 以 `O_RDONLY` 且不使用 `EVIOCGRAB` 打开设备，不影响游戏读取、Steam Input、模拟器独占抓取或力反馈震动。

## 技术原理简述

- **为什么需要 `kp20d-init`？**
  北通 KP 系列多模手柄在插入时会等待主机查询 Microsoft OS 1.0 Extended Compat ID 描述符（`bRequestType=0xC0, bRequest=0xEE, wIndex=4`，返回 `XUSB10`）。Linux 默认不会主动发送该请求，导致手柄超时切换模式。
- **为什么 USB 有线 XInput 仍会每 4~5 秒断连？**
  通过 `usbmon` 抓包确认，即使完成 `XUSB10` 描述符读取，Linux `xpad` 驱动在没有任何进程持有 `/dev/input/event*` 时会调用 `xpad_close()` 停止提交 EP 1 IN 中断传输。KP20D 固件检测到主机约 4 秒未轮询 EP 1 IN 后会主动断开并重枚举 USB。通过 systemd 模板服务按设备生命周期自动持有只读 fd，可让 `xpad` 保持与 Windows `xusb22.sys` 一致的持续轮询行为，且无需维护 DKMS 内核补丁。

## 许可证

[MIT License](LICENSE)
