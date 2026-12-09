cmake_minimum_required(VERSION 3.14)
project(p2p_uplug VERSION "0.1.0")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Boost REQUIRED)
find_library(SODIUM_LIBRARY sodium REQUIRED)

add_library(p2p_uplug
  src/transport.cpp
)

add_library(p2p_uplug::p2p_uplug ALIAS p2p_uplug)

set_target_properties(p2p_uplug PROPERTIES
  POSITION_INDEPENDENT_CODE ON #!!!
)

target_include_directories(p2p_uplug
  PUBLIC ${PROJECT_SOURCE_DIR}/include
)
target_link_libraries(p2p_uplug 
  PRIVATE
    ${SODIUM_LIBRARY}
    Boost::boost
)

if(DEFINED SKBUILD)
  find_package(pybind11 CONFIG REQUIRED)

  pybind11_add_module(_p2p_uplug
    bindings/python_api.cpp
  )

  target_link_libraries(_p2p_uplug 
    PRIVATE 
      p2p_uplug::p2p_uplug
  )

  install(TARGETS _p2p_uplug
    LIBRARY DESTINATION p2p_uplug
    RUNTIME DESTINATION p2p_uplug
  )

endif()
