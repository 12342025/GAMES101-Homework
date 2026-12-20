cmake_minimum_required(VERSION 3.15)

project(Rasterizer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找 Eigen 和 OpenCV
find_package(Eigen3 CONFIG REQUIRED)
find_package(OpenCV REQUIRED)

# 创建可执行文件
add_executable(Rasterizer
    main.cpp
    rasterizer.hpp
    rasterizer.cpp
    Triangle.hpp
    Triangle.cpp
)

# 链接第三方库
target_link_libraries(Rasterizer PRIVATE
    Eigen3::Eigen
    ${OpenCV_LIBS}
)

# OpenCV 头文件目录
target_include_directories(Rasterizer PRIVATE
    ${OpenCV_INCLUDE_DIRS}
    "D:/dev/vcpkg/installed/x64-windows/include"
)
