cmake_minimum_required(VERSION 3.16)

project(TokenUsageLite VERSION 0.3.8 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 5.12 REQUIRED COMPONENTS Widgets Svg)

add_executable(TokenUsageLite WIN32
    src/main.cpp
    src/AppSettings.cpp
    src/AppSettings.h
    src/UsageData.cpp
    src/UsageData.h
    src/UsageEngine.cpp
    src/UsageEngine.h
    src/PricingCatalog.cpp
    src/PricingCatalog.h
    src/ReferenceUi.cpp
    src/ReferenceUi.h
    src/MainWindow.cpp
    src/MainWindow.h
    assets/icons.qrc
)

target_link_libraries(TokenUsageLite PRIVATE Qt5::Widgets Qt5::Svg)
if(WIN32)
    target_sources(TokenUsageLite PRIVATE
        resources/TokenUsageLite.manifest
        resources/TokenUsageLite.rc
    )
    target_link_libraries(TokenUsageLite PRIVATE dwmapi gdi32)
endif()
target_compile_definitions(TokenUsageLite PRIVATE
    QT_DEPRECATED_WARNINGS
    NOMINMAX
)

if(MSVC)
    target_compile_options(TokenUsageLite PRIVATE /W4 /utf-8)
endif()

add_custom_command(TARGET TokenUsageLite POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:TokenUsageLite>/engine"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tokscale/tokscale.exe"
        "$<TARGET_FILE_DIR:TokenUsageLite>/engine/tokscale.exe"
)
