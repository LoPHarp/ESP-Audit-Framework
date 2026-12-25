cmake_minimum_required(VERSION 3.16)
project(EspAuditController LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 SerialPort ShaderTools)
qt_standard_project_setup(REQUIRES 6.5)

if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

qt_add_executable(EspAuditController
    src/main.cpp
    src/SerialLink.cpp
    src/SerialLink.h
)

set_target_properties(EspAuditController PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Theme и Fx - синглтоны (один общий экземпляр палитры и флагов анимации на всё
# приложение), поэтому им нужен QT_QML_SINGLETON_TYPE.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/Fx.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/I18n.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(EspAuditController
    URI EspAuditController
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/Fx.qml
        qml/I18n.qml
        qml/Backdrop.qml
        qml/Scanline.qml
        qml/GlitchText.qml
        qml/GlitchWord.qml
        qml/NeonPanel.qml
        qml/NeonButton.qml
        qml/NeonCheck.qml
        qml/NeonField.qml
        qml/NeonSwitch.qml
        qml/NeonComboBox.qml
        qml/NeonSpinBox.qml
        qml/Tag.qml
        qml/Bar.qml
        qml/BarChart.qml
        qml/Spark.qml
        qml/StatusDot.qml
        qml/SignalBars.qml
        qml/Divider.qml
        qml/Icon.qml
)

# Матрица-дождь + сетка + скан-линии фона. Компилируется в .qsb и кладётся в тот
# же QML-ресурс, поэтому Backdrop.qml грузит её как "shaders/rain.frag.qsb".
qt_add_shaders(EspAuditController "espaudit_shaders"
    PREFIX "/qt/qml/EspAuditController"
    FILES qml/shaders/rain.frag
    OUTPUTS qml/shaders/rain.frag.qsb
)

# Иконка приложения — отдельный ресурс с простым префиксом ":/icons", чтобы
# путь не зависел от раскладки QML-модуля (используется и в main.cpp, и в QML).
qt_add_resources(EspAuditController "appicons"
    PREFIX "/icons"
    BASE "qml/assets"
    FILES
        qml/assets/appicon.png
        qml/assets/emblem.png
        qml/assets/redglow.png
)

target_link_libraries(EspAuditController PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::SerialPort
)
