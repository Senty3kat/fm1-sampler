cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  message(FATAL_ERROR "Use the Vita toolchain file")
endif()
project(fm1sampler_vita C CXX)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=gnu++17 -O2 -Wall -Wno-unused -include cstdint")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -Wall -Wno-unused")

set(ENGINE ${CMAKE_SOURCE_DIR}/engine)
file(GLOB ENGINE_CXX ${ENGINE}/dsp/*.cpp ${ENGINE}/session/*.cpp ${ENGINE}/app/*.cpp ${ENGINE}/ui/*.cpp)
set(ENGINE_C ${ENGINE}/3rdparty/kissfft/kiss_fft.c ${ENGINE}/3rdparty/kissfft/kiss_fftr.c)

add_executable(${PROJECT_NAME}
  vita/main.cpp
  ${ENGINE_CXX}
  ${ENGINE_C}
)
target_include_directories(${PROJECT_NAME} PRIVATE
  ${ENGINE}/dsp ${ENGINE}/session ${ENGINE}/app ${ENGINE}/ui ${ENGINE}/3rdparty/kissfft
)
target_link_libraries(${PROJECT_NAME}
  vita2d
  SceDisplay_stub
  SceGxm_stub
  SceSysmem_stub
  SceCtrl_stub
  SceTouch_stub
  SceAudio_stub
  SceAppMgr_stub
  SceCommonDialog_stub
  SceLibKernel_stub
  SceSysmodule_stub
  ScePower_stub
  ScePgf_stub
  ScePvf_stub
  pthread
  m
  c
)

set(VITA_APP_NAME "FM1 Sampler")
set(VITA_TITLEID  "FMSAM00001")
set(VITA_VERSION  "00.10")
vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME})
set(VPK_FILES)
file(GLOB_RECURSE SAMPLE_FILES "${CMAKE_SOURCE_DIR}/samples/*")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/vpk_samples")
foreach(f ${SAMPLE_FILES})
  file(RELATIVE_PATH rel "${CMAKE_SOURCE_DIR}" "${f}")
  string(REPLACE " " "_" safe "${rel}")
  configure_file("${f}" "${CMAKE_BINARY_DIR}/vpk_samples/${safe}" COPYONLY)
  list(APPEND VPK_FILES FILE "${CMAKE_BINARY_DIR}/vpk_samples/${safe}" "${safe}")
endforeach()
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE ${CMAKE_SOURCE_DIR}/sce_sys/icon0.png sce_sys/icon0.png
  ${VPK_FILES}
)
