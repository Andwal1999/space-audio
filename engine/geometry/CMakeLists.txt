add_library(space_geometry STATIC src/RoomMesh.cpp src/RoomShape.cpp)
target_include_directories(space_geometry PUBLIC include)
target_link_libraries(space_geometry PUBLIC space::core)
add_library(space::geometry ALIAS space_geometry)
