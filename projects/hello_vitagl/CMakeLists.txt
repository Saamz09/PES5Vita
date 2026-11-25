cmake_minimum_required(VERSION 3.16)

# Toolchain VitaSDK : VITASDK est défini par env.sh
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "VITASDK n'est pas défini : lance d'abord 'source /c/Gxming/PS2VITA/env.sh'")
  endif()
endif()

project(hello_vitagl C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "PS2VITA Hello")
set(VITA_TITLEID  "PSVT00001")   # 4 lettres + 5 chiffres, unique sur la console
set(VITA_VERSION  "01.00")

# -Wl,-q garde les relocations, nécessaires à vita-elf-create
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-q -Wall -O2")

add_executable(${PROJECT_NAME} src/main.c)

# Liste reprise des exemples officiels de vitaGL, plus SceCtrl pour la manette
target_link_libraries(${PROJECT_NAME}
  vitaGL vitashark SceShaccCgExt mathneon taihen_stub
  SceShaccCg_stub SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub
  SceCtrl_stub SceAppMgr_stub SceCommonDialog_stub
  stdc++ c m
)

vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME})
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
)
