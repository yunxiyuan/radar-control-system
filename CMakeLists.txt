cmake_minimum_required(VERSION 3.20)
project(RadarControlSystem VERSION 1.0.0 LANGUAGES CXX)

# ── C++17 标准 ──────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ── 依赖 ──────────────────────────────────────────
find_package(Qt6 QUIET COMPONENTS Widgets)
find_library(LIBMODBUS_LIBRARY NAMES modbus libmodbus)
find_path(LIBMODBUS_INCLUDE_DIR NAMES modbus/modbus.h)

# ── 源文件（全平铺在一个文件夹） ──────────────────
set(SOURCES
    # 通信层
    PosixSerialAdaptor.cpp
    ModbusAdaptor.cpp
    SimulatedSerialAdaptor.cpp
    # 协议层
    CRadarProtocol.cpp
    # 业务层
    CDataProcessor.cpp
    CConfigManager.cpp
    CAlarmEngine.cpp
    CDataLogger.cpp
)

set(HEADERS
    ISerialPort.h
    PosixSerialAdaptor.h
    ModbusAdaptor.h
    SimulatedSerialAdaptor.h
    FrameTypes.h
    CRadarProtocol.h
    CDataProcessor.h
    CConfigManager.h
    CAlarmEngine.h
    CDataLogger.h
)

# Windows 专用
if(WIN32)
    list(APPEND SOURCES Win32SerialAdaptor.cpp)
    list(APPEND HEADERS Win32SerialAdaptor.h)
endif()

# ── 核心库（无 GUI，可独立测试） ──────────────────
add_library(radar_core STATIC ${SOURCES} ${HEADERS})
target_include_directories(radar_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(LIBMODBUS_LIBRARY AND LIBMODBUS_INCLUDE_DIR)
    target_include_directories(radar_core PRIVATE ${LIBMODBUS_INCLUDE_DIR})
    target_link_libraries(radar_core PRIVATE ${LIBMODBUS_LIBRARY})
    target_compile_definitions(radar_core PUBLIC HAS_LIBMODBUS=1)
    message(STATUS "libmodbus found: ${LIBMODBUS_LIBRARY}")
else()
    message(STATUS "libmodbus not found — ModbusAdaptor will be stub-only")
endif()

# ── GUI 可执行文件（Qt6） ──────────────────────────
if(Qt6_FOUND)
    set(GUI_SOURCES
        main.cpp
        MainWindow.cpp
        RadarPPIView.cpp
        ParameterDialog.cpp
        AlarmPanel.cpp
    )
    set(GUI_HEADERS
        MainWindow.h
        RadarPPIView.h
        ParameterDialog.h
        AlarmPanel.h
    )

    add_executable(radar_control ${GUI_SOURCES} ${GUI_HEADERS})
    target_link_libraries(radar_control PRIVATE radar_core Qt6::Widgets)
else()
    message(STATUS "Qt6 not found, building only core library")
endif()

# ── 测试 ──────────────────────────────────────────
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    enable_testing()

    add_executable(test_protocol test_protocol.cpp)
    target_link_libraries(test_protocol PRIVATE radar_core)
    add_test(NAME ProtocolTest COMMAND test_protocol)

    add_executable(test_business test_business.cpp)
    target_link_libraries(test_business PRIVATE radar_core)
    add_test(NAME BusinessTest COMMAND test_business)

    add_executable(test_simulator test_simulator.cpp)
    target_link_libraries(test_simulator PRIVATE radar_core)
    add_test(NAME SimulatorTest COMMAND test_simulator)
endif()
