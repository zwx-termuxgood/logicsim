# 蜂鸣器波形合成：纯计算，只依赖 Qt Core，可在无声卡环境下单元测试。
add_library(logicsim_synth STATIC BuzzerSynth.h BuzzerSynth.cpp)
target_include_directories(logicsim_synth PUBLIC "${LOGICSIM_INCLUDE_ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(logicsim_synth PUBLIC Qt6::Core)

# 真实出声：依赖 Qt Multimedia，仅链接到应用本体。
add_library(logicsim_audio STATIC BuzzerAudio.h BuzzerAudio.cpp)
target_include_directories(logicsim_audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(logicsim_audio PUBLIC logicsim_synth Qt6::Core Qt6::Multimedia)
