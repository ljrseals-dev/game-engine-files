cmake_minimum_required(VERSION 3.14)
project(UnrealisticEngineInstallConsumer LANGUAGES CXX)

find_package(UnrealisticEngine 0.4 CONFIG REQUIRED)
add_executable(install_consumer main.cpp)
target_link_libraries(install_consumer PRIVATE UnrealisticEngine::ue)
