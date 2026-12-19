find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Test)

add_executable(test_gpuinfo
  test_gpuinfo.cpp
  ${CMAKE_SOURCE_DIR}/src/gpuinfo.cpp
)
target_include_directories(test_gpuinfo PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_gpuinfo PRIVATE Qt6::Core Qt6::Test)
if(WIN32)
  target_link_libraries(test_gpuinfo PRIVATE dxgi dxguid)
endif()
add_test(NAME gpuinfo COMMAND test_gpuinfo)

add_executable(test_mix_transition_order
  test_mix_transition_order.cpp
  ${CMAKE_SOURCE_DIR}/src/models/mixtransitionorder.cpp
)
target_include_directories(test_mix_transition_order PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_mix_transition_order PRIVATE Qt6::Core Qt6::Test PkgConfig::mlt++)
add_test(NAME mix_transition_order COMMAND test_mix_transition_order)

add_executable(test_proxy_retime test_proxy_retime.cpp)
target_include_directories(test_proxy_retime PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_proxy_retime PRIVATE Qt6::Core Qt6::Test PkgConfig::mlt++)
add_test(NAME proxy_retime COMMAND test_proxy_retime)

add_executable(test_dataqueue
  test_dataqueue.cpp
)
target_include_directories(test_dataqueue PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_dataqueue PRIVATE Qt6::Core Qt6::Test)
add_test(NAME dataqueue COMMAND test_dataqueue)

add_executable(test_proxyencode
  test_proxyencode.cpp
  ${CMAKE_SOURCE_DIR}/src/proxyencode.cpp
)
target_include_directories(test_proxyencode PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_proxyencode PRIVATE Qt6::Core Qt6::Test)
add_test(NAME proxyencode COMMAND test_proxyencode)

add_executable(test_exportpresetdialog
  test_exportpresetdialog.cpp
  ${CMAKE_SOURCE_DIR}/src/dialogs/addencodepresetdialog.cpp
)
target_include_directories(test_exportpresetdialog PRIVATE ${CMAKE_SOURCE_DIR}/src/dialogs)
target_link_libraries(test_exportpresetdialog PRIVATE Qt6::Widgets Qt6::Test)
add_test(NAME exportpresetdialog COMMAND test_exportpresetdialog -platform offscreen)

add_executable(test_addonqmlgenerator
  test_addonqmlgenerator.cpp
  ${CMAKE_SOURCE_DIR}/src/controllers/addonqmlgenerator.cpp
)
target_include_directories(test_addonqmlgenerator PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_addonqmlgenerator PRIVATE Qt6::Core Qt6::Test PkgConfig::mlt++)
add_test(NAME addonqmlgenerator COMMAND test_addonqmlgenerator)

add_executable(test_subtitles
  test_subtitles.cpp
  ${CMAKE_SOURCE_DIR}/src/models/subtitles.cpp
)
target_include_directories(test_subtitles PRIVATE ${CMAKE_SOURCE_DIR}/src/models)
target_link_libraries(test_subtitles PRIVATE Qt6::Core Qt6::Test)
add_test(NAME subtitles COMMAND test_subtitles)

add_executable(test_mcpserver
  test_mcpserver.cpp
  ${CMAKE_SOURCE_DIR}/src/mcp/forumsearch.cpp
  ${CMAKE_SOURCE_DIR}/src/mcp/httpserver.cpp
  ${CMAKE_SOURCE_DIR}/src/mcp/mcpclient.cpp
  ${CMAKE_SOURCE_DIR}/src/mcp/mcpserver.cpp
  ${CMAKE_SOURCE_DIR}/src/mcp/shotcuttools.cpp
  ${CMAKE_SOURCE_DIR}/src/mcp/toolregistry.cpp
)
target_include_directories(test_mcpserver PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/CuteLogger/include
)
target_compile_definitions(test_mcpserver PRIVATE SHOTCUT_MCP_NO_DEFAULT_TOOLS=1)
target_link_libraries(test_mcpserver PRIVATE Qt6::Core Qt6::Network Qt6::Test CuteLogger)
add_test(NAME mcpserver COMMAND test_mcpserver)

add_executable(test_credentialstore
  test_credentialstore.cpp
  ${CMAKE_SOURCE_DIR}/src/credentialstore.cpp
)
target_include_directories(test_credentialstore PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_credentialstore PRIVATE Qt6::Core Qt6::Test)
if(WIN32)
  target_link_libraries(test_credentialstore PRIVATE advapi32)
endif()
add_test(NAME credentialstore COMMAND test_credentialstore)

# Patti'studio: YouTube chapter text from timeline markers (Empatti brief).
add_executable(test_youtube_chapters
  test_youtube_chapters.cpp
  ${CMAKE_SOURCE_DIR}/src/youtubechapters.cpp
)
target_include_directories(test_youtube_chapters PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_youtube_chapters PRIVATE Qt6::Core Qt6::Test)
add_test(NAME youtube_chapters COMMAND test_youtube_chapters)

# Patti'studio: keyframe easing curve pictures (Empatti brief).
add_executable(test_easing_curve
  test_easing_curve.cpp
  ${CMAKE_SOURCE_DIR}/src/easingcurve.cpp
)
target_include_directories(test_easing_curve PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_easing_curve PRIVATE Qt6::Core Qt6::Test)
add_test(NAME easing_curve COMMAND test_easing_curve)

# Patti'studio: electric / neon frames round a logo's outline (Lottie).
add_executable(test_animated_outline
  test_animated_outline.cpp
  ${CMAKE_SOURCE_DIR}/src/animatedoutline.cpp
)
target_include_directories(test_animated_outline PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_animated_outline PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME animated_outline COMMAND test_animated_outline)

# Patti'studio: the owner's logo for logo animations (dark background keyed).
add_executable(test_brand_logo
  test_brand_logo.cpp
  ${CMAKE_SOURCE_DIR}/src/brandlogo.cpp
)
target_include_directories(test_brand_logo PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_brand_logo PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME brand_logo COMMAND test_brand_logo)

# Patti'studio: shadow plates and Rating Bars follow the edited text.
add_executable(test_preset_links
  test_preset_links.cpp
  ${CMAKE_SOURCE_DIR}/src/presetlinks.cpp
)
target_include_directories(test_preset_links PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_definitions(test_preset_links PRIVATE PATTI_FILTER_SETS="${CMAKE_SOURCE_DIR}/filter-sets")
target_link_libraries(test_preset_links PRIVATE Qt6::Core Qt6::Test PkgConfig::mlt++)
add_test(NAME preset_links COMMAND test_preset_links)

# Patti'studio: the stat card's Before/After tools (change view, hidden
# values, segmented bars, light pass, Seeker theme).
add_executable(test_statcard_seeker
  test_statcard_seeker.cpp
  ${CMAKE_SOURCE_DIR}/src/statcard.cpp
  ${CMAKE_SOURCE_DIR}/src/scoreboard.cpp
)
target_include_directories(test_statcard_seeker PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_statcard_seeker PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME statcard_seeker COMMAND test_statcard_seeker -platform offscreen)
