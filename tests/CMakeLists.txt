add_custom_target(archolos_native_tests)

function(archolos_test name library)
  set(target archolos_${name})
  add_executable(${target} EXCLUDE_FROM_ALL ${target}.cpp)
  target_link_libraries(${target} PRIVATE ${library})
  # Release builds must still evaluate assertions, including archive reads.
  target_compile_options(${target} PRIVATE -UNDEBUG -Wall -Wextra -Werror)
  target_link_options(${target} PRIVATE -Wl,-dead_strip)
  target_include_directories(${target} SYSTEM PRIVATE
      "${PROJECT_SOURCE_DIR}/lib/ZenKit/include"
      "${PROJECT_SOURCE_DIR}/lib/Tempest/Engine/include")
  add_test(NAME ${target} COMMAND ${target} ${ARGN})
  set_tests_properties(${target} PROPERTIES LABELS archolos)
  add_dependencies(archolos_native_tests ${target})
endfunction()

archolos_test(cpu32 archolos_shared)
target_link_options(archolos_cpu32 PRIVATE -Wl,-dead_strip_dylibs)

set(data "${PROJECT_SOURCE_DIR}/work/native-ru/Data")
set(scripts "${data}/KM_ScriptsRU.mod")
archolos_test(model_tags zenkit "${data}/KM_Anims.mod" "${data}/Anims.vdf" "${data}/Anims_Addon.vdf")
archolos_test(subtitles zenkit "${data}/KM_Videos.mod" "${scripts}")
archolos_test(media zenkit "${data}/KM_Music.mod")
archolos_test(runtime archolos_shared "${scripts}")
target_link_libraries(archolos_runtime PRIVATE OpenGothic)
archolos_test(ai_sound archolos_shared "${scripts}")
target_link_libraries(archolos_ai_sound PRIVATE OpenGothic)
archolos_test(assets zenkit "${data}")
archolos_test(compare_bytes archolos_shared "${scripts}")
archolos_test(item_description archolos_shared "${scripts}")
archolos_test(ru_menu zenkit "${scripts}")
archolos_test(hardcore zenkit "${scripts}")
archolos_test(world_load archolos_shared "${data}/KM_Worlds.mod" "${scripts}" "${data}/KM_Meshes.mod"
    ARCHOLOS_MAINLAND.ZEN ARCHOLOS_ISLAND.ZEN ARCHOLOS_SEWERS.ZEN ARCHOLOS_SILVERMINE.ZEN
    ARCHOLOS_ULRYK.ZEN ARCHOLOS_VOLFZACKE.ZEN ARCHOLOS_ENDGAME.ZEN)
target_link_libraries(archolos_media PRIVATE Tempest)
archolos_test(adapter archolos_shared)
archolos_test(rain Tempest)
archolos_test(font_upscale OpenGothic)
archolos_test(command_visibility OpenGothic)
archolos_test(gamepad Tempest)
target_sources(archolos_gamepad PRIVATE "${PROJECT_SOURCE_DIR}/common/utils/gamepadbindings.cpp")
