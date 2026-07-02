# 雷达显控系统 Linux 跨平台移植 —— 项目总结

## 一、项目概况

| 项目项 | 详情 |
|--------|------|
| **项目名称** | RadarControlSystem（雷达控制与显控系统） |
| **源程序** | Windows VC6 MFC 激光雷达上位机（CSDN 开源项目） |
| **目标平台** | Linux (Ubuntu 64-bit) + Windows 双平台 |
| **技术标准** | IEC 61158 / Modbus RTU 工业标准 |
| **语言标准** | C++17 |
| **构建系统** | CMake 3.20+ |
| **GUI 框架** | Qt 6.x（`CMAKE_AUTOMOC` 启用） |
| **通信库** | libmodbus (可选) / termios (Linux) / Win32 API (Windows) |
| **代码总量** | **3,357 行**（30 个文件） |
| **测试覆盖** | 2 个测试套件，10 个测试用例 |
| **源目录** | `D:\com_cn_test\radar_migration\` |
| **VM 共享目录** | `D:\share_file\radar_migration\` |

---

## 二、架构设计（4 层分层 + 依赖倒置）

```
┌──────────────────────────────────────────────────────────────────┐
│  GUI 层（Qt6）                                                   │
│  main.cpp → MainWindow → RadarPPIView (PPI 圆形显控)             │
│                        → AlarmPanel  (告警列表)                   │
│                        → ParameterDialog (参数设置)               │
├──────────────────────────────────────────────────────────────────┤
│  业务逻辑层（纯 C++17，跨平台）                                    │
│  CDataProcessor   — 数据采集引擎（串口→协议→帧→运动检测）          │
│  CConfigManager   — INI 风格配置文件读写                          │
│  CAlarmEngine     — 告警触发/确认/回调引擎                        │
│  CDataLogger      — 二进制帧日志记录与回放                        │
├──────────────────────────────────────────────────────────────────┤
│  协议层                                                          │
│  CRadarProtocol   — 帧解析状态机 + CRC-16 + 极→直坐标转换         │
│  FrameTypes       — 数据类型与协议常量                            │
├──────────────────────────────────────────────────────────────────┤
│  通信抽象层（ISerialPort 接口 → 策略模式）                         │
│  Win32SerialAdaptor  (Windows: CreateFile/DCB/ReadFile)          │
│  PosixSerialAdaptor  (Linux:   termios/ioctl RS485/select)      │
│  ModbusAdaptor       (双平台: libmodbus, IEC 61158)              │
├──────────────────────────────────────────────────────────────────┤
│  硬件层                                                          │
│  RS485 总线 → [雷达设备1] [雷达设备2] ...                         │
└──────────────────────────────────────────────────────────────────┘
```

**关键设计原则：**
- **依赖倒置**：业务层只依赖 `ISerialPort` 接口，不直接调用平台 API
- **策略模式**：编译时通过 `#ifdef _WIN32` 选择 `Win32SerialAdaptor` 或 `PosixSerialAdaptor`
- **Qt 信号槽**：后台线程通过 `QMetaObject::invokeMethod` 安全跨线程更新 GUI

---

## 三、文件清单

### 构建系统
| # | 文件 | 行数 | 职责 |
|---|------|:---:|------|
| 1 | `CMakeLists.txt` | 101 | 顶层构建：核心库 + GUI + 2 个测试目标 |

### 通信层（6 文件）
| # | 文件 | 行数 | 职责 |
|---|------|:---:|------|
| 2 | `ISerialPort.h` | 47 | 串口抽象接口（纯虚类） |
| 3 | `Win32SerialAdaptor.h` | 52 | Windows 原生串口封装 |
| 4 | `Win32SerialAdaptor.cpp` | 175 | CreateFile/DCB/COMMTIMEOUTS 实现 |
| 5 | `PosixSerialAdaptor.h` | 54 | Linux termios 串口封装 |
| 6 | `PosixSerialAdaptor.cpp` | 291 | termios + TIOCSRS485 + select 实现 |
| 7 | `ModbusAdaptor.h` | 53 | IEC 61158 Modbus RTU 封装（libmodbus） |
| 8 | `ModbusAdaptor.cpp` | 194 | modbus_new_rtu / modbus_receive 实现 |

### 协议层（2 文件）
| # | 文件 | 行数 | 职责 |
|---|------|:---:|------|
| 9 | `FrameTypes.h` | 66 | 数据结构：ScanPoint、RadarFrame、ProtocolFrame、ParseState 枚举、协议常量 |
| 10 | `CRadarProtocol.h` | 93 | 协议解析器：constexpr CRC-16 查找表、feedBytes 状态机、坐标转换 |
| 11 | `CRadarProtocol.cpp` | 168 | 状态机实现 + extractPoints + polarToCartesian |

### 业务层（8 文件）
| # | 文件 | 行数 | 职责 |
|---|------|:---:|------|
| 12 | `CDataProcessor.h` | 85 | 数据处理引擎：采集线程、帧缓冲、运动检测 |
| 13 | `CDataProcessor.cpp` | 155 | pollLoop + 背景差分 + 帧回调 |
| 14 | `CConfigManager.h` | 80 | INI 配置管理器（模板化 get/set） |
| 15 | `CConfigManager.cpp` | 78 | INI 解析/序列化（支持注释） |
| 16 | `CAlarmEngine.h` | 65 | 告警引擎：触发/确认/历史/回调 |
| 17 | `CAlarmEngine.cpp` | 86 | 去重 + 回调分发 + 历史管理 |
| 18 | `CDataLogger.h` | 47 | 二进制帧记录与回放 |
| 19 | `CDataLogger.cpp` | 99 | 自定义格式：[seq:4][ts:8][count:4][points...] |

### GUI 层（10 文件）
| # | 文件 | 行数 | 职责 |
|---|------|:---:|------|
| 20 | `main.cpp` | 61 | Qt 应用入口 + 暗色主题样式表 |
| 21 | `MainWindow.h` | 74 | 主窗口（QMainWindow） |
| 22 | `MainWindow.cpp` | 283 | 菜单/工具栏/状态栏/采集控制/回放 |
| 23 | `RadarPPIView.h` | 66 | PPI 雷达显控（QWidget） |
| 24 | `RadarPPIView.cpp` | 174 | QPainter 绘制：扫描线 + 距离环 + 目标点 + 余辉 |
| 25 | `ParameterDialog.h` | 49 | 参数设置对话框（QDialog） |
| 26 | `ParameterDialog.cpp` | 135 | 串口/雷达参数表单 + INI 绑定 |
| 27 | `AlarmPanel.h` | 36 | 告警面板（QWidget） |
| 28 | `AlarmPanel.cpp` | 75 | QListWidget + 按严重性着色 |

### 测试层（2 文件）
| # | 文件 | 行数 | 测试数 |
|---|------|:---:|:---:|
| 29 | `test_protocol.cpp` | 192 | 6 项：CRC 校验(2)、帧解析、坏帧、坐标转换、点提取、分片接收 |
| 30 | `test_business.cpp` | 153 | 4 项：ConfigManager、AlarmEngine、DataLogger、DataProcessor |

---

## 四、协议解析状态机

```
FeedBytes (逐字节)
  │
  ├─ WaitHeaderHigh ──→ (0xFA) ──→ WaitHeaderLow
  │                                    │
  │                              (0xFB) ↓
  │                           WaitHeaderLow ──→ ReadCommand
  │                                                │
  │                                          (1 字节) ↓
  │                                          ReadLength ──→ ReadData
  │                                          (2 字节小端)     │
  │                                                     (N 字节) ↓
  │                                                     ReadCRC ──→ FrameComplete
  │                                                     (2 字节)       │
  │                                                               ┌────┴────┐
  │                                                          CRC 正确    CRC 错误
  │                                                              ↓          ↓
  │                                                    onFrame(帧)    m_crcErrors++
  │                                                              ↓
  └──────────────────── 回到 WaitHeaderHigh ←─────────────────────┘
```

---

## 五、已修复问题清单（12 个 Bug）

| # | 问题 | 文件 | 根因 | 修复 |
|---|------|------|------|------|
| 1 | `constants::FRAME_HEADER_SIZE` 不存在 | `CRadarProtocol.cpp` | FrameTypes.h 只有 `MIN_FRAME_LEN` | 用显式常量表达式替代 |
| 2 | `LIBMODBUS_FOUND` 永为 false | `CMakeLists.txt` | `find_library`/`find_path` 不设置 `<PKG>_FOUND` | 改为检查独立变量 |
| 3 | `radar::CAlarmEngine` 命名空间错误 | `MainWindow.h/.cpp` | 类在全局命名空间 | 去掉 `radar::` 前缀 |
| 4 | 缺少 `<mutex>` 头文件 | `MainWindow.h` | 使用 `std::mutex` 但未包含 | 添加 `#include <mutex>` |
| 5 | 递归 mutex 死锁 | `PosixSerialAdaptor.cpp` | `open()` 持锁调用 `close()` | 拆分 `closeNoLock()` 内部方法 |
| 6 | `std::span` 不可用 | `CRadarProtocol.h/.cpp` | C++20 特性，项目用 C++17 | 改为 `const T*, size_t` |
| 7 | `CRadarProtocol` 类型未声明 | `CDataProcessor.h` | 缺少 include | 添加 + 内联函数移至 .cpp |
| 8 | vtable/staticMetaObject 未定义 | 全局 | Qt MOC 未运行 | `set(CMAKE_AUTOMOC ON)` |
| 9 | `feedBytes` 参数不匹配 | `test_protocol.cpp` | 签名改为指针后测试未更新 | 4 处改为 `.data(), .size()` |
| 10 | `PosixSerialAdaptor` Windows 不可用 | `test_business.cpp` | 无条件使用 Linux 类 | `#ifdef _WIN32` 条件编译 |
| 11 | **CRC 期望值错误** | `test_protocol.cpp:28` | `01 03 04 00 0A 00 14` 的 CRC 是 `0x3EDA` 不是 `0x979A` | 修正期望值 |
| 12 | **DataLogger 数据未刷盘** | `CDataLogger.cpp` | `ofstream::write` 后未 `flush`，`loadAll` 读不到 | 在 `writeFrame` 中添加 `out.flush()` |

---

## 六、关键技术决策

| 决策点 | 选择 | 原因 |
|--------|------|------|
| C++ 标准 | **C++17** | GCC 部分版本不支持 C++20 `std::span` |
| Qt MOC | **CMAKE_AUTOMOC ON** | Q_OBJECT 宏需要 MOC 生成元对象代码 |
| 参数传递 | **const T*, size_t** | 替代 `std::span`，C++17 兼容 |
| 串口抽象 | **ISerialPort + 策略模式** | 业务层零改动即可跨平台 |
| RS485 方向控制 | **`ioctl(TIOCSRS485)`** (Linux) | 内核原生支持，无需手动 RTS |
| CRC 计算 | **编译期 constexpr 查找表** | 零运行时初始化开销 |
| GUI 线程安全 | **QMetaObject::invokeMethod + Qt::QueuedConnection** | 后台线程安全更新 UI |
| 通信标准 | **libmodbus (IEC 61158)** | 成熟工业库，双平台可用 |
| 数据记录格式 | **自定义二进制格式** | 紧凑高效，适合长时间采集 |
| mutex 策略 | **非递归锁 + 内部无锁方法** | 避免递归锁性能开销和死锁风险 |

---

## 七、构建与运行

### Linux (VMware 共享目录)
```bash
cd /mnt/hgfs/share_file/radar_migration
rm -rf build && mkdir build && cd build
cmake .. && make -j$(nproc)

# 运行测试
./test_protocol    # 协议解析：6 项测试
./test_business    # 业务逻辑：4 项测试

# 运行 GUI（需要显示环境）
./radar_control
```

### Windows
```bash
cmake -B build -G "Visual Studio 17 2022"
cmake --build build
```

---

## 八、当前状态

| 维度 | 状态 |
|------|:----:|
| 通信抽象层（3 适配器） | ✅ |
| 协议解析引擎 | ✅ |
| 业务逻辑模块（4 模块） | ✅ |
| GUI 界面（4 窗口 + 暗色主题） | ✅ |
| 构建系统 CMake | ✅ |
| 单元测试（2 套件 × 10 用例） | ✅ 全部通过 |
| Linux GCC 编译（零错误零警告） | ✅ |
| **集成测试（真实雷达硬件）** | ⬜ 待验证 |
| **长时间稳定性拷机** | ⬜ 待验证 |

---

## 九、MFC → 现代 C++ 迁移映射

| VC6 MFC 原组件 | 迁移后 | 说明 |
|:---|:---|:---|
| `CWinApp` | `QApplication` + `main.cpp` | 应用入口 |
| `CMainFrame` | `MainWindow` (QMainWindow) | 主窗口框架 |
| `CView` / `CDC::OnDraw` | `RadarPPIView` (QPainter) | PPI 绘图 |
| `CDialog` | `ParameterDialog` (QDialog) | 参数设置 |
| `CArray<>` | `std::vector<>` | 动态数组 |
| `CString` | `std::string` | 字符串 |
| `CFile / CArchive` | `std::ofstream / std::ifstream` | 文件 I/O |
| `CWinApp::WriteProfileString` | `CConfigManager` | 配置持久化 |
| `CreateFile / ReadFile` | `ISerialPort → PosixSerialAdaptor` | 串口通信（跨平台） |
| `CnComm::OnReceive` | `CRadarProtocol::feedBytes` | 协议解析 |
| MSBuild (.dsp/.vcxproj) | CMakeLists.txt | 构建系统 |
| GDI 位图/笔/刷 | QPainter / QPen / QBrush | 2D 绘图 |
| 无标准协议 | ModbusAdaptor (IEC 61158) | 工业标准新增 |

---

## 十、目录结构

```
radar_migration/
├── CMakeLists.txt              # 顶层构建（101 行）
├── PROJECT_SUMMARY.md          # 本文档
│
├── 通信抽象层
│   ├── ISerialPort.h           # 串口接口（47 行）
│   ├── Win32SerialAdaptor.h    # Windows 适配器头（52 行）
│   ├── Win32SerialAdaptor.cpp  # Windows 适配器实现（175 行）
│   ├── PosixSerialAdaptor.h    # Linux 适配器头（54 行）
│   ├── PosixSerialAdaptor.cpp  # Linux 适配器实现（291 行）
│   ├── ModbusAdaptor.h         # Modbus 适配器头（53 行）
│   └── ModbusAdaptor.cpp       # Modbus 适配器实现（194 行）
│
├── 协议层
│   ├── FrameTypes.h            # 数据类型 + 协议常量（66 行）
│   ├── CRadarProtocol.h        # 协议解析器头（93 行）
│   └── CRadarProtocol.cpp      # 协议解析器实现（168 行）
│
├── 业务层
│   ├── CDataProcessor.h        # 数据处理引擎头（85 行）
│   ├── CDataProcessor.cpp      # 数据处理引擎实现（155 行）
│   ├── CConfigManager.h        # 配置管理器头（80 行）
│   ├── CConfigManager.cpp      # 配置管理器实现（78 行）
│   ├── CAlarmEngine.h          # 告警引擎头（65 行）
│   ├── CAlarmEngine.cpp        # 告警引擎实现（86 行）
│   ├── CDataLogger.h           # 数据记录器头（47 行）
│   └── CDataLogger.cpp         # 数据记录器实现（99 行）
│
├── GUI 层
│   ├── main.cpp                # 程序入口 + 暗色主题（61 行）
│   ├── MainWindow.h            # 主窗口头（74 行）
│   ├── MainWindow.cpp          # 主窗口实现（283 行）
│   ├── RadarPPIView.h          # PPI 显控头（66 行）
│   ├── RadarPPIView.cpp        # PPI 显控实现（174 行）
│   ├── ParameterDialog.h       # 参数对话框头（49 行）
│   ├── ParameterDialog.cpp     # 参数对话框实现（135 行）
│   ├── AlarmPanel.h            # 告警面板头（36 行）
│   └── AlarmPanel.cpp          # 告警面板实现（75 行）
│
└── 测试
    ├── test_protocol.cpp       # 协议测试（192 行，6 用例）
    └── test_business.cpp       # 业务测试（153 行，4 用例）
```
