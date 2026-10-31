set(USER_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Func/PageManager.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Tasks/KeyTask.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Tasks/SensorTask.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Func/HWDataAccess.c
    ${CMAKE_CURRENT_SOURCE_DIR}/GUI/Screens/ui_EnvPage.c
    ${CMAKE_CURRENT_SOURCE_DIR}/GUI/Screens/ui_NavPage.c
    ${CMAKE_CURRENT_SOURCE_DIR}/GUI/IMGS/img_compass_needle_png.c
    ${CMAKE_CURRENT_SOURCE_DIR}/GUI/Screens/ui_HomePage.c
    ${CMAKE_CURRENT_SOURCE_DIR}/GUI/Screens/ui_HeartRatePage.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Filter/highpass/highpass.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Filter/lowpass/lowpass.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RingBuf/RingBuf.c
    
)
set(USER_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}/Func
    ${CMAKE_CURRENT_SOURCE_DIR}/Tasks
    ${CMAKE_CURRENT_SOURCE_DIR}/GUI/Screens
    ${CMAKE_CURRENT_SOURCE_DIR}/Filter/highpass
    ${CMAKE_CURRENT_SOURCE_DIR}/Filter/lowpass
    ${CMAKE_CURRENT_SOURCE_DIR}/Filter
    ${CMAKE_CURRENT_SOURCE_DIR}/RingBuf
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${USER_SOURCES})
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${USER_INCLUDES})
