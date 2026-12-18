cmake_minimum_required(VERSION 3.16)
project(gxde-picker LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# 自动处理 Qt 的 MOC、UIC、RCC
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# ---------- 查找 Qt6 组件 ----------
find_package(Qt6 6.9 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    DBus
    LinguistTools
)

if(NOT TARGET Qt6::GuiPrivate)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
endif()

qt_standard_project_setup(REQUIRES 6.9)

# ---------- Wayland 截屏依赖 ----------
# 界面使用 GXTK7 (QtQuick.Controls.Gxde) 的 QML 样式，运行时加载，无需链接。
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED wayland-client)
pkg_check_modules(EGL REQUIRED egl)

# ---------- 可执行文件 ----------
qt_add_executable(${PROJECT_NAME}
    src/main.cpp
    src/clipboard.cpp
    src/clipboard.h
    src/dbusnotify.cpp
    src/dbusnotify.h
    src/settings.cpp
    src/settings.h
    src/utils.cpp
    src/utils.h
    src/waylandcapture.cpp
    src/waylandcapture.h
    src/protocols/kywc-capture-v1-protocol.c
    src/protocols/kywc-capture-v1-client-protocol.h
    src/protocols/kywc-output-v1-protocol.c
    src/protocols/kywc-output-v1-client-protocol.h
    gxde-picker.qrc
)

# ---------- QML 界面 ----------
qt_add_qml_module(${PROJECT_NAME}
    URI GxdePicker
    VERSION 1.0
    QML_FILES
        qml/Main.qml
    SOURCES
        src/picker.cpp
        src/picker.h
        src/magnifier.cpp
        src/magnifier.h
)

# ---------- 包含路径 ----------
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${WAYLAND_CLIENT_INCLUDE_DIRS}
    ${EGL_INCLUDE_DIRS}
)

# ---------- 链接库 ----------
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::DBus
    ${WAYLAND_CLIENT_LIBRARIES}
    ${EGL_LIBRARIES}
)

# ---------- 编译宏 ----------
target_compile_definitions(${PROJECT_NAME} PRIVATE
    DSR_LANG_PATH="${CMAKE_INSTALL_PREFIX}/share/${PROJECT_NAME}/translations"
)

# ---------- 翻译处理 ----------
file(GLOB TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/gxde-picker_*.ts)
qt_add_lrelease(${PROJECT_NAME}
    TS_FILES ${TS_FILES}
    QM_FILES_OUTPUT_VARIABLE QM_FILES
)

install(FILES ${QM_FILES}
    DESTINATION share/${PROJECT_NAME}/translations
)

# ---------- 安装 ----------
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)

install(FILES gxde-picker.desktop
    DESTINATION share/applications
)

install(FILES com.gxde.Picker.service
    DESTINATION share/dbus-1/services
)
