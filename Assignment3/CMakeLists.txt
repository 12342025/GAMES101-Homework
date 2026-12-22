cmake_minimum_required(VERSION 3.10)
project(Rasterizer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 解决 MSVC 的 C4819 编码警告
if(MSVC)
    add_compile_options(/utf-8)
endif()

# 查找依赖库
find_package(OpenCV REQUIRED)
find_package(Eigen3 CONFIG REQUIRED)

# 保留项目自身的头文件目录
include_directories(./include)

# 创建可执行文件
add_executable(Rasterizer
    main.cpp
    rasterizer.hpp
    rasterizer.cpp
    global.hpp
    Triangle.hpp
    Triangle.cpp
    Texture.hpp
    Texture.cpp
    Shader.hpp
    OBJ_Loader.h
)

# 配置依赖库
target_link_libraries(Rasterizer
    Eigen3::Eigen
    ${OpenCV_LIBS}
)