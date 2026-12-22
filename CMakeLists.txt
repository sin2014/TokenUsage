cmake_minimum_required(VERSION 3.16)

project(TokenUsage VERSION 0.3.9 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 5.12 REQUIRED COMPONENTS Widgets Svg)

add_executable(TokenUsage WIN32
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

target_link_libraries(TokenUsage PRIVATE Qt5::Widgets Qt5::Svg)
if(WIN32)
    target_sources(TokenUsage PRIVATE
        resources/TokenUsage.manifest
        resources/TokenUsage.rc
    )
    target_link_libraries(TokenUsage PRIVATE dwmapi gdi32)
endif()
target_compile_definitions(TokenUsage PRIVATE
    QT_DEPRECATED_WARNINGS
    NOMINMAX
)

if(MSVC)
    target_compile_options(TokenUsage PRIVATE /W4 /utf-8)
endif()

add_custom_command(TARGET TokenUsage POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:TokenUsage>/engine"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tokscale/tokscale.exe"
        "$<TARGET_FILE_DIR:TokenUsage>/engine/tokscale.exe"
)
