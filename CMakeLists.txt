cmake_minimum_required(VERSION 3.16)
project(Copycat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)

add_executable(${PROJECT_NAME} main.cpp
    Canvas.h
    Nodes.h
    SaveSystem.h
    InspectorPanel.h
    WorkspaceUI.h
    ProbabilityNodes.h
    ConstantNodes.h
    LogicNodes.h
    TimeMathNodes.h
    GeometryNodes.h
    VisualAudioNodes.h
    AudioNodes.h
    CodeExporter.h
    VideoRecorder.h
    ContextMenu.h
    ContextMenuUI.h
    TopMenuBar.h
    CustomExprNode.h
)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/icon.bmp ${CMAKE_CURRENT_BINARY_DIR}/icon.bmp COPYONLY)
target_include_directories(${PROJECT_NAME} PRIVATE ${SDL2_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE ${SDL2_LIBRARIES})
