cmake_minimum_required(VERSION 3.18)
project(JAS LANGUAGES CXX)

find_path(BOOST_HEADERS boost/multiprecision/cpp_int.hpp HINTS "${Boost_INCLUDE_DIR}" REQUIRED)
add_executable(jas src/main.cpp)
target_compile_features(jas PRIVATE cxx_std_17)
set_target_properties(jas PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(jas PRIVATE src)
target_include_directories(jas SYSTEM PRIVATE "${BOOST_HEADERS}")
