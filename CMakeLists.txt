cmake_minimum_required(VERSION 3.16)
project(FileIntegrityMonitor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Включаем только AUTOMOC, AUTOUIC отключаем
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Sql Concurrent)

set(SOURCES
    main.cpp
    mainwindow.cpp
)

set(HEADERS
    mainwindow.h
    ui_mainwindow.h  # Добавляем наш ручной файл
)

add_executable(FileIntegrityMonitor ${SOURCES} ${HEADERS})

target_link_libraries(FileIntegrityMonitor 
    Qt6::Core 
    Qt6::Widgets 
    Qt6::Sql 
    Qt6::Concurrent
)