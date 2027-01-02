add_executable(race_rivals ${dir}/tools/train_rivals.cpp) # writes Rivals.h
target_link_libraries(race_rivals PRIVATE box2d::box2d)
