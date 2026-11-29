# pb_audio: XAudio2 output and procedural placeholder effects.
add_library(pb_audio_synth STATIC
    src/synth.cpp)
target_include_directories(pb_audio_synth PUBLIC include)
target_link_libraries(pb_audio_synth PUBLIC pb_options)

add_library(pb_audio STATIC
    src/xaudio2_device.cpp)
target_link_libraries(pb_audio PUBLIC pb_audio_synth pb_engine PRIVATE pb_options xaudio2 ole32)
