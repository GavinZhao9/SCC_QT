cmake_minimum_required(VERSION 3.21)

if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

project(NSCC_QT VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "构建类型" FORCE)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core)

# ---------------------------------------------------------------------------
# 核心库：不含任何界面代码，可被自测程序直接链接
# ---------------------------------------------------------------------------
add_library(scc_core STATIC
    src/automation/AutomationProtocol.cpp
    src/core/Hex.cpp
    src/core/CheckSum.cpp
    src/core/PortParams.cpp
    src/core/Settings.cpp
    src/core/SerialPortWorker.cpp
    src/core/SerialManager.cpp
    src/core/SelfTest.cpp
    src/core/I18n.cpp
)

target_include_directories(scc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(scc_core PUBLIC Qt6::Core)

target_compile_definitions(scc_core PUBLIC
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_WARNINGS
)

if(MSVC)
    target_compile_options(scc_core PUBLIC /W4 /permissive- /utf-8 /Zc:__cplusplus)
    set(CMAKE_RC_FLAGS
        "${CMAKE_RC_FLAGS} /I \"${CMAKE_CURRENT_SOURCE_DIR}/resources\"")
endif()

# ---------------------------------------------------------------------------
# 无界面自测
# ---------------------------------------------------------------------------
add_executable(scc_selftest selftest/main.cpp)
target_link_libraries(scc_selftest PRIVATE scc_core)

set_target_properties(scc_selftest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# ---------------------------------------------------------------------------
# 图形界面（界面文件齐备后由 SCC_BUILD_GUI=ON 打开）
# ---------------------------------------------------------------------------
option(SCC_BUILD_GUI "构建图形界面主程序" OFF)

if(SCC_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Gui Widgets Network)

    add_executable(SCC WIN32
        resources/nscc.rc
        src/main.cpp
        src/automation/AutomationServer.cpp
        src/automation/McpStdioServer.cpp
        src/ui/MainWindow.cpp
        src/ui/LogView.cpp
        src/ui/SendPane.cpp
        src/ui/Dialogs.cpp
        src/ui/AppleStyle.cpp
        src/ui/AppIcon.cpp
        src/ui/TitleBar.cpp
        src/ui/WindowChrome.cpp
        src/ui/Theme.cpp
        src/ui/ToolIcons.cpp
        src/ui/MessageDialog.cpp
        src/ui/PopupDownComboBox.h
    )

    find_package(Qt6 REQUIRED COMPONENTS PrintSupport)

    target_link_libraries(SCC PRIVATE scc_core Qt6::Gui Qt6::Widgets Qt6::Network
        Qt6::PrintSupport dwmapi)

    if(MSVC)
        # C4458：参数名 data 与 QWidget::data 同名。Qt 项目中这是纯噪音，
        # 保留 /W4 其余告警，只关掉这一条。
        target_compile_options(SCC PRIVATE /wd4458)
    endif()

    set_target_properties(SCC PROPERTIES
        OUTPUT_NAME "NSCC"
        WIN32_EXECUTABLE TRUE
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )

    # -----------------------------------------------------------------------
    # GUI 主题热切换冒烟测试（不打开真实串口）
    # -----------------------------------------------------------------------
    add_executable(scc_uitest
        selftest/ui_main.cpp
        src/ui/Dialogs.cpp
        src/ui/LogView.cpp
        src/ui/MessageDialog.cpp
        src/ui/SendPane.cpp
        src/ui/Theme.cpp
        src/ui/ToolIcons.cpp
        src/ui/WindowChrome.cpp
    )

    target_link_libraries(scc_uitest PRIVATE scc_core Qt6::Gui Qt6::Widgets)
    if(WIN32)
        target_link_libraries(scc_uitest PRIVATE dwmapi)
    endif()

    set_target_properties(scc_uitest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
endif()

# ---------------------------------------------------------------------------
# 单文件分发器：将已部署的 NSCC 运行目录嵌入一个无 Qt 依赖的启动器。
# .rc 清单由 pack-single.ps1 生成，正常开发构建默认关闭。
# ---------------------------------------------------------------------------
set(SCC_BUILD_SINGLE_FILE OFF CACHE BOOL "构建自解压单文件 EXE")
set(SCC_SINGLE_FILE_RC "" CACHE FILEPATH "自解压单文件资源清单")

if(SCC_BUILD_SINGLE_FILE)
    if(NOT WIN32)
        message(FATAL_ERROR "SCC_BUILD_SINGLE_FILE is only supported on Windows")
    endif()
    if(NOT EXISTS "${SCC_SINGLE_FILE_RC}")
        message(FATAL_ERROR "SCC_SINGLE_FILE_RC does not exist: ${SCC_SINGLE_FILE_RC}")
    endif()

    add_executable(SCC_OneFile WIN32
        resources/nscc.rc
        tools/single_file/Launcher.cpp
        ${SCC_SINGLE_FILE_RC}
    )
    target_compile_definitions(SCC_OneFile PRIVATE UNICODE _UNICODE)
    target_link_libraries(SCC_OneFile PRIVATE shell32 ole32)
    if(MSVC)
        target_compile_options(SCC_OneFile PRIVATE /W4 /permissive- /utf-8)
        set_property(TARGET SCC_OneFile PROPERTY MSVC_RUNTIME_LIBRARY
            "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    set_target_properties(SCC_OneFile PROPERTIES
        OUTPUT_NAME "NSCC-OneFile"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
endif()
