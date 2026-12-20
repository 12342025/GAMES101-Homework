
cmake_minimum_required(VERSION 3.15)

project(Rasterizer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找第三方库
find_package(OpenCV REQUIRED)
find_package(Eigen3 CONFIG REQUIRED)

# 创建可执行文件
add_executable(Rasterizer
    main.cpp
    rasterizer.hpp
    rasterizer.cpp
    global.hpp
    Triangle.hpp
    Triangle.cpp
)

# 添加头文件搜索路径
target_include_directories(Rasterizer PRIVATE
    ${OpenCV_INCLUDE_DIRS}
    "D:/dev/vcpkg/installed/x64-windows/include"
)

# 链接第三方库
target_link_libraries(Rasterizer PRIVATE
    ${OpenCV_LIBS}
    Eigen3::Eigen
)

# MSVC 使用 UTF-8 编码，解决 C4819
if(MSVC)
    target_compile_options(Rasterizer PRIVATE /utf-8)
endif()
