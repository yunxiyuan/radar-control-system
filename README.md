# 雷达控制与显控系统 — Linux 跨平台移植

Windows VC6 MFC 激光雷达上位机 → Linux/Windows 跨平台现代 C++ 重写，通信层符合 **IEC 61158 / Modbus RTU** 工业标准。

## 技术栈

| 项目 | 内容 |
|------|------|
| 语言 | C++17 |
| 构建 | CMake 3.20+ |
| GUI | Qt 6.x |
| 通信 | libmodbus (IEC 61158) / termios (Linux) / Win32 API |
| 测试 | 自包含 CTest 单元测试 |

## 架构

```
GUI 层 (Qt6)         MainWindow → RadarPPIView / ParameterDialog / AlarmPanel
─────────────────────────────────────────────────────────────────────
业务层 (纯 C++17)     CDataProcessor / CConfigManager / CAlarmEngine / CDataLogger
─────────────────────────────────────────────────────────────────────
协议层                CRadarProtocol (状态机帧解析 + CRC-16 + 坐标转换)
─────────────────────────────────────────────────────────────────────
通信抽象层            ISerialPort 接口
                      ├── Win32SerialAdaptor  (Windows)
                      ├── PosixSerialAdaptor  (Linux termios)
                      └── ModbusAdaptor       (IEC 61158, 双平台)
─────────────────────────────────────────────────────────────────────
硬件层                RS485 总线 → 雷达设备
```

## 目录结构

```
radar_migration/
├── CMakeLists.txt               # 顶层构建
├── README.md
├── PROJECT_SUMMARY.md           # 详细项目总结
│
├── 通信抽象层
│   ├── ISerialPort.h            # 串口抽象接口
│   ├── Win32SerialAdaptor.h/.cpp
│   ├── PosixSerialAdaptor.h/.cpp
│   └── ModbusAdaptor.h/.cpp     # IEC 61158 Modbus RTU
│
├── 协议层
│   ├── FrameTypes.h             # 数据类型 + 协议常量
│   └── CRadarProtocol.h/.cpp    # 帧解析 + CRC-16 + 坐标转换
│
├── 业务层
│   ├── CDataProcessor.h/.cpp    # 数据采集引擎 + 运动检测
│   ├── CConfigManager.h/.cpp    # INI 配置读写
│   ├── CAlarmEngine.h/.cpp      # 告警逻辑引擎
│   └── CDataLogger.h/.cpp       # 二进制数据记录与回放
│
├── GUI 层
│   ├── main.cpp                 # 入口 + 暗色主题
│   ├── MainWindow.h/.cpp        # 主窗口
│   ├── RadarPPIView.h/.cpp      # PPI 圆形显控
│   ├── ParameterDialog.h/.cpp   # 参数设置
│   └── AlarmPanel.h/.cpp        # 告警面板
│
└── 测试
    ├── test_protocol.cpp        # 协议测试 (6 项)
    └── test_business.cpp        # 业务测试 (4 项)
```

## 快速开始

### Linux

```bash
# 安装依赖
sudo apt install build-essential cmake qt6-base-dev libmodbus-dev

# 编译
cd radar_migration
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)

# 运行测试
./test_protocol    # 6 项通过
./test_business    # 4 项通过

# 运行 GUI
./radar_control
```

### Windows

```bash
cmake -B build -G "Visual Studio 17 2022"
cmake --build build
```

## MFC → 现代 C++ 转换对照

### 数据类型

| VC6 MFC | 现代 C++ |
|---------|----------|
| `CArray<T>` | `std::vector<T>` |
| `CString` | `std::string` |
| `CByteArray` | `std::vector<uint8_t>` |
| `new` / `delete` | `std::unique_ptr<T>` |
| `CRITICAL_SECTION` | `std::mutex` + `std::lock_guard` |
| `BOOL` / `TRUE` / `FALSE` | `bool` / `true` / `false` |

### GUI 框架

| MFC | Qt 6 |
|-----|------|
| `CWinApp::InitInstance()` | `QApplication` + `main()` |
| `CMainFrame` (CFrameWnd) | `MainWindow` (QMainWindow) |
| `CDialog` | `QDialog` |
| `CView::OnDraw(CDC*)` | `QWidget::paintEvent(QPaintEvent*)` |
| `CListCtrl` | `QListWidget` |
| `CButton` | `QPushButton` |
| `CToolBar` | `QToolBar` |
| `CStatusBar` | `QStatusBar` |
| `CMenu` | `QMenuBar` |
| `MessageBox()` | `QMessageBox` |
| `SetTimer()` | `QTimer` |

### GDI 绘图 → QPainter

| MFC GDI | Qt QPainter |
|---------|-------------|
| `CDC* pDC` | `QPainter painter(this)` |
| `pDC->SelectObject(&pen)` | `painter.setPen(QPen(...))` |
| `pDC->SelectObject(&brush)` | `painter.setBrush(QBrush(...))` |
| `pDC->Ellipse(...)` | `painter.drawEllipse(...)` |
| `pDC->MoveTo()` + `LineTo()` | `painter.drawLine()` |
| `pDC->SetPixel(x, y, c)` | `painter.drawPoint(x, y)` |
| `pDC->TextOut(x, y, s)` | `painter.drawText(x, y, s)` |
| `RGB(r, g, b)` | `QColor(r, g, b)` |

### 串口通信

| Win32 API | Linux POSIX |
|-----------|-------------|
| `CreateFile("COM3", ...)` | `open("/dev/ttyUSB0", O_RDWR)` |
| `DCB` + `SetCommState()` | `struct termios` + `tcsetattr()` |
| `COMMTIMEOUTS` | `VMIN`/`VTIME` + `select()` |
| `ReadFile()` / `WriteFile()` | `read()` / `write()` |
| `RTS_CONTROL_TOGGLE` | `ioctl(TIOCSRS485)` |

### 配置存储

```cpp
// MFC 原写法
CString port = AfxGetApp()->GetProfileString("Serial", "Port", "COM1");
AfxGetApp()->WriteProfileString("Serial", "Port", "/dev/ttyUSB0");

// 现代 C++
CConfigManager cfg("radar_config.ini");
cfg.load();
auto port = cfg.get<std::string>("Serial", "Port", "COM1");
cfg.set<std::string>("Serial", "Port", "/dev/ttyUSB0");
cfg.save();
```

## 雷达 PPI 绘图逐行对照

```cpp
// ═══════════ MFC 原写法 ═══════════
void CRadarView::OnDraw(CDC* pDC) {
    CRect rect; GetClientRect(&rect);
    int cx = rect.Width() / 2, cy = rect.Height() / 2;
    int r  = min(cx, cy) - 20;

    // 背景圆
    CPen pen(PS_SOLID, 1, RGB(0, 255, 0));
    pDC->SelectObject(&pen);
    pDC->SelectStockObject(NULL_BRUSH);
    pDC->Ellipse(cx-r, cy-r, cx+r, cy+r);

    // 距标圈 (4个)
    for (int i = 1; i <= 4; i++) {
        int rr = r * i / 4;
        pDC->Ellipse(cx-rr, cy-rr, cx+rr, cy+rr);
    }

    // 扫描线
    double rad = m_azimuth * 3.14159 / 180.0;
    pDC->MoveTo(cx, cy);
    pDC->LineTo(cx + r*cos(rad), cy - r*sin(rad));

    // 目标点
    for (int i = 0; i < m_targets.GetSize(); i++) {
        auto& pt = m_targets[i];
        pDC->SetPixel(
            cx + pt.range * r / m_maxRange * cos(pt.azimuth*3.14159/180.0),
            cy - pt.range * r / m_maxRange * sin(pt.azimuth*3.14159/180.0),
            RGB(255, 255, 0));
    }
}

// ═══════════ Qt 重写 ═══════════
void RadarPPIView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    double cx = width() / 2.0, cy = height() / 2.0;
    double r  = std::min(cx, cy) - 20.0;

    // 背景圆 (填充)
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 20, 0));
    p.drawEllipse(QPointF(cx, cy), r, r);

    // 距标圈 (4个同心虚线圆)
    QPen gridPen(QColor(0, 80, 0), 1, Qt::DashLine);
    p.setPen(gridPen);
    p.setBrush(Qt::NoBrush);
    for (int i = 1; i <= 4; i++)
        p.drawEllipse(QPointF(cx, cy), r*i/4.0, r*i/4.0);

    // 扫描线 (反锯齿)
    double rad = qDegreesToRadians(m_azimuth);
    p.setPen(QPen(QColor(0, 255, 0), 1.5));
    p.drawLine(QPointF(cx, cy),
               QPointF(cx + r*cos(rad), cy - r*sin(rad)));

    // 目标点 (3px 矢量圆点)
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::yellow);
    for (const auto& pt : m_currentFrame.points) {
        if (!pt.isValid()) continue;
        double rad2 = qDegreesToRadians(pt.azimuth);
        p.drawEllipse(QPointF(
            cx + pt.range * r / m_maxRange * cos(rad2),
            cy - pt.range * r / m_maxRange * sin(rad2)), 3, 3);
    }
}
```

## 协议解析

```
FeedBytes (逐字节状态机)
  0xFA → 0xFB → 命令 → 长度(2B小端) → 数据(N字节) → CRC(2B) → 回调
                                                              ├─ CRC 正确 → onFrame()
                                                              └─ CRC 错误 → crcErrors++
```

- 帧头: `0xFA 0xFB`
- CRC-16: MODBUS 多项式 0x8005, 初始值 0xFFFF, 编译期 constexpr 生成查找表
- 支持分片接收: 状态机自动拼接, 不依赖整帧到达

### IEC 61158 (Modbus RTU)

- **libmodbus**: 实现 Modbus RTU/ASCII/TCP 协议，自动处理 CRC、超时重试
- **功能码映射**: 读保持寄存器(0x03)、读输入寄存器(0x04)、写单寄存器(0x06)、写多寄存器(0x10)
- 未安装 libmodbus 时自动退化为 stub 模式，不影响编译

## 新增能力（原 MFC 项目没有的）

| 新增项 | 说明 |
|--------|------|
| **IEC 61158 合规** | Modbus RTU 工业标准，libmodbus 封装 |
| **跨平台** | 同一份代码 Win/Linux 均可编译 |
| **单元测试** | 10 个自动化测试用例 |
| **编译期 CRC 表** | constexpr 查找表，零运行时开销 |
| **数据回放** | 二进制日志 + 逐帧回放 |
| **运动目标检测** | 背景差分算法（滑动平均，α=0.1） |
| **告警历史** | 去重 + 确认 + 1000 条有界历史 |
| **暗色主题** | Qt 全局样式表，雷达行业标准配色 |
| **分片帧接收** | 状态机自动拼接，不丢帧 |

## 测试

```bash
# 协议层 (6 项)
./test_protocol
# CRC 校验(2) · 帧解析 · 坏帧处理 · 坐标转换 · 点提取 · 分片接收

# 业务层 (4 项)
./test_business
# ConfigManager · AlarmEngine · DataLogger · DataProcessor
```

## 许可

基于 CSDN 开源项目"VC6 激光雷达 MFC 上位机"协议逻辑参考，代码全部用 C++17 + Qt6 + CMake 重新实现。
