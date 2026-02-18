cmake_minimum_required(VERSION 3.20.0)

# nRF Connect SDK application
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(v2_bionic_palate VERSION 2.0.0)

# Application core sources
target_sources(app PRIVATE
    src/main.c
    src/ble_hid.c
    src/sensor_fusion.c
    src/tinyml_saliva.c
    src/power_mgmt.c
    src/haptic.c
    src/ipc_comm.c
)

# Include directories
target_include_directories(app PRIVATE
    src/
    src/include/
)

# Edge Impulse TinyML model (when available)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/ei_model/edge-impulse-sdk")
    message(STATUS "Edge Impulse model found — enabling TinyML inference")
    add_definitions(-DEI_MODEL_AVAILABLE=1)

    target_include_directories(app PRIVATE
        src/ei_model/
        src/ei_model/edge-impulse-sdk/
        src/ei_model/edge-impulse-sdk/classifier/
        src/ei_model/model-parameters/
        src/ei_model/tflite-model/
    )

    FILE(GLOB EI_SOURCES
        "src/ei_model/edge-impulse-sdk/classifier/*.cpp"
        "src/ei_model/model-parameters/*.cpp"
        "src/ei_model/tflite-model/*.cpp"
    )
    target_sources(app PRIVATE ${EI_SOURCES})

    # Math library for floating-point NN operations
    target_link_libraries(app PRIVATE m)
else()
    message(WARNING "Edge Impulse model not found — TinyML inference disabled")
    add_definitions(-DEI_MODEL_AVAILABLE=0)
endif()

# Compiler flags
target_compile_options(app PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -O2
)
