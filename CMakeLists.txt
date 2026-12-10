cmake_minimum_required(VERSION 3.16)

project(HyperUpscaler VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(HyperUpscaler WIN32
    main.cpp
    engine.hpp
    stb_image.h
    stb_image_write.h
)

target_compile_definitions(HyperUpscaler PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(HyperUpscaler PRIVATE /W3 /EHsc)
else()
    target_compile_options(HyperUpscaler PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # Dağıtılabilir, statik çalıştırılabilir
    target_link_options(HyperUpscaler PRIVATE
        -static
        -static-libgcc
        -static-libstdc++
    )
endif()

target_link_libraries(HyperUpscaler PRIVATE
    comdlg32
    gdi32
    shell32
)

install(TARGETS HyperUpscaler RUNTIME DESTINATION .)
