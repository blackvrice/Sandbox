# 테스트. 레벨·라벨은 docs/13-TESTING.md 2장.
#   ctest --preset <p> -L unit     빠른 단위 테스트
#   ctest --preset <p> -L arch     아키텍처 경계

# ---------------------------------------------------------------------------
# GenesyraTests (doctest)
# ---------------------------------------------------------------------------
add_executable(GenesyraTests
    main.cpp
    unit/ide/test_ide.cpp
    unit/foundation/test_hash.cpp
    unit/foundation/test_sha256.cpp
    unit/foundation/test_text_position.cpp
    unit/foundation/test_handle.cpp
    unit/foundation/test_error.cpp
    unit/foundation/test_file_io.cpp
    unit/foundation/test_assert.cpp
    unit/foundation/test_log.cpp
    unit/foundation/test_diag.cpp
    unit/foundation/test_small_vector.cpp
    unit/foundation/test_job_system.cpp
    unit/foundation/test_utf8.cpp
    unit/foundation/test_semver.cpp
    unit/script/test_lexer.cpp
    unit/script/test_parser.cpp
    unit/script/test_checker.cpp
    unit/script/test_language_service.cpp
    unit/script/test_formatter.cpp
    unit/script/test_runtime_contract.cpp
    unit/script/test_bytecode.cpp
    unit/script/test_vm.cpp
    unit/script/test_script_debugger.cpp
    unit/script/test_script_debug_session.cpp
    unit/script/test_language_index.cpp
    unit/script/test_script_capability.cpp
    unit/script/test_script_timers.cpp
    unit/script/test_script_state.cpp
    unit/script/test_script_prephysics.cpp
    unit/script/test_physics_commands.cpp
    unit/script/test_contact_events.cpp
    unit/script/test_client_render.cpp
    unit/script/test_diagnostic_help.cpp
    unit/script/test_script_host.cpp
    unit/script/test_components.cpp
    unit/script/test_component_host.cpp
    unit/script/test_engine_components.cpp
    unit/script/test_script_structural.cpp
    unit/script/test_script_random.cpp
    unit/script/test_stdlib_array.cpp
    unit/script/test_stdlib_callbacks.cpp
    unit/script/test_stdlib_collections.cpp
    unit/script/test_stdlib_seq.cpp
    unit/script/test_stdlib_algo.cpp
    unit/script/test_stdlib_graph.cpp
    unit/script/test_script_engine_queries.cpp
    unit/script/test_script_systems.cpp
    unit/script/test_script_callbacks.cpp
    unit/script/test_script_budget.cpp
    unit/script/test_client_scripts.cpp
    unit/script/test_client_lifecycle.cpp
    unit/script/test_client_events.cpp
    unit/script/test_client_actions.cpp
    unit/script/test_script_protection.cpp
    unit/ecs/test_entity_manager.cpp
    unit/ecs/test_component.cpp
    unit/ecs/test_registry.cpp
    unit/ecs/test_view.cpp
    unit/ecs/test_ecb.cpp
    unit/ecs/test_catalog_serialization.cpp
    unit/ecs/test_field_access.cpp
    unit/ecs/test_dynamic_component.cpp
    property/test_registry_property.cpp
    unit/core/test_sim_constants.cpp
    unit/core/test_random.cpp
    unit/core/test_command_queue.cpp
    unit/core/test_spatial_index.cpp
    unit/core/test_simulation_world.cpp
    unit/core/test_scenario.cpp
    unit/core/test_world_grid.cpp
    unit/core/test_prefab_lifecycle.cpp
    unit/core/test_pathfinding.cpp
    unit/core/test_ai_systems.cpp
    unit/core/test_collision_trigger.cpp
    unit/core/test_replay.cpp
    unit/persist/test_world_save.cpp
    unit/persist/test_sample_saves.cpp
    unit/persist/test_save_migration.cpp
    unit/content/test_content_loader.cpp
    unit/content/test_content_overlay.cpp
    unit/content/test_prefab_variants.cpp
    unit/content/test_pack_manifest.cpp
    unit/content/test_script_content.cpp
    unit/content/test_pack_import.cpp
    unit/content/test_script_overlay.cpp
    unit/project/test_game_project.cpp
    unit/project/test_project_template.cpp
    unit/project/test_v012_integration.cpp
    unit/project/test_game_package.cpp
    unit/project/test_asset_database.cpp
    unit/project/test_asset_groups.cpp
    unit/ui/test_ui_document.cpp
    unit/ui/test_ui_layout.cpp
    unit/ui/test_ui_render.cpp
    unit/ui/test_ui_binding.cpp
    unit/ui/test_ui_strings.cpp
    unit/ui/test_ui_controls.cpp
    unit/ui/test_ui_textinput.cpp
    unit/ui/test_ui_choice.cpp
    unit/ui/test_ui_scroll.cpp
    unit/uihost/test_ui_host.cpp
    unit/uihost/test_document_view.cpp
    unit/uihost/test_display_list_composer.cpp
    unit/uihost/test_font_text_measure.cpp
    unit/project/test_export_profile.cpp
    unit/project/test_pack_source.cpp
    unit/project/test_git_source.cpp
    unit/project/test_resolve.cpp
    unit/project/test_install.cpp
    unit/project/test_pack_template.cpp
    unit/project/test_package_rejects.cpp
    unit/project/test_diagnostics.cpp
    unit/game/test_game_rules.cpp
    unit/game/test_player_action.cpp
    unit/game/test_player_signal.cpp
    unit/game/test_player_table.cpp
    unit/game/test_game_score.cpp
    unit/game/test_trigger_run.cpp
    unit/game/test_play_script.cpp
    unit/game/test_mana_regen_sample.cpp
    unit/game/test_omok_sample.cpp
    unit/content/test_trigger.cpp
    property/test_spatial_property.cpp
    unit/server/test_server_options.cpp
    unit/tools/test_sim_check_options.cpp
    unit/tools/test_sbx_options.cpp
    unit/tools/test_genesyra_cli.cpp
    unit/tools/test_program_version.cpp # APP-F-02 (ADR-0265)
    unit/hub/test_hub.cpp # APP-E-01 (ADR-0246)
    unit/tools/test_net_probe_options.cpp
    unit/platform/test_input.cpp
    unit/platform/test_gamepad.cpp
    unit/platform/test_action_map.cpp
    unit/platform/test_audio_output.cpp
    unit/render/test_rhi_helpers.cpp
    unit/render/test_image.cpp
    unit/render/test_pipeline_validation.cpp
    unit/render/test_shader_msl.cpp
    unit/render/test_sprite_logic.cpp
    unit/render/test_world_logic.cpp
    unit/network/test_bitstream.cpp
    unit/network/test_messages.cpp
    unit/network/test_transport.cpp
    unit/network/test_server_host.cpp
    unit/network/test_enet.cpp
    unit/network/test_replication.cpp
    unit/network/test_client_view.cpp
    unit/network/test_interest.cpp
    unit/network/test_roles_overlay.cpp
    unit/network/test_world_ops.cpp
    unit/network/test_game_control.cpp
    unit/network/test_multi_client.cpp
    unit/editor/test_editor.cpp
    unit/editor/test_undo.cpp
    unit/editor/test_hierarchy_service.cpp
    unit/editor/test_data_form.cpp
    unit/editor/test_command_service.cpp
    unit/editor/test_document_service.cpp
    unit/editor/test_ide_link.cpp
    unit/editor/test_editor_undo_line.cpp
    unit/editor/test_project_service.cpp
    unit/editor/test_ui_design_service.cpp
    unit/editor/test_ui_designer_panel.cpp
    unit/editor/test_asset_browser.cpp
    unit/editor/test_build_service.cpp
    unit/editor/test_autosave_service.cpp
    unit/editor/test_layout_service.cpp
    unit/editor/test_project_files.cpp
    unit/editor/test_prefab_from_entity.cpp
    unit/editor/test_studio_home_data.cpp
    unit/editor/test_console_panel.cpp
    unit/editor/test_command_palette.cpp
    unit/editor/test_test_service.cpp
    unit/editor/test_editor_roles.cpp
    unit/editor/test_editor_world_change.cpp
    unit/editor/test_trigger_form.cpp
    unit/editor/test_script_editor.cpp
    unit/editor/test_script_assist.cpp
    unit/editor/test_script_debug_service.cpp
    unit/editor/test_script_navigation.cpp
    unit/editor/test_pack_groups.cpp
    # 앱·도구 코드 중 순수 로직은 테스트에 직접 컴파일해 넣는다 (exe 를 링크할 수 없으므로)
    "${PROJECT_SOURCE_DIR}/apps/server/ServerOptions.cpp"
    "${PROJECT_SOURCE_DIR}/tools/sim_check/SimCheckOptions.cpp"
    "${PROJECT_SOURCE_DIR}/tools/sbx/SbxOptions.cpp"
    "${PROJECT_SOURCE_DIR}/tools/sbx/Process.cpp"
    "${PROJECT_SOURCE_DIR}/tools/genesyra/GenesyraCliOptions.cpp" # APP-E-03 (ADR-0245)
    "${PROJECT_SOURCE_DIR}/apps/hub/HubOptions.cpp" # APP-E-01 (ADR-0246)
    "${PROJECT_SOURCE_DIR}/tools/net_probe/NetProbeOptions.cpp"
)
if(SBX_BUILD_CLIENT)
    target_sources(GenesyraTests PRIVATE
        unit/client/test_application.cpp
        unit/client/test_studio_shell.cpp
        unit/client/test_sprite_drop.cpp
        unit/client/test_player_mode.cpp
        unit/client/test_network_session.cpp
        unit/client/test_imgui_layer.cpp
        unit/client/test_editor_session.cpp
        unit/client/test_roles_content.cpp
        unit/client/test_client_script_session.cpp
        unit/client/test_client_event_session.cpp
        unit/client/test_world_panel.cpp
        unit/client/test_game_panel.cpp
        unit/client/test_action_panel.cpp
        unit/client/test_game_ui_layer.cpp
        unit/client/test_play_keys.cpp
        unit/client/test_tilemap.cpp
        unit/client/test_animation.cpp
        unit/client/test_input_triggers.cpp
        unit/client/test_pack_materials.cpp
        unit/client/test_user_settings.cpp
        unit/client/test_font_fallback.cpp
        unit/client/test_key_bindings.cpp
        unit/client/test_app_states.cpp
        unit/client/test_world_controls.cpp
        unit/client/test_world_step.cpp
        unit/client/test_game_world_frame.cpp
        unit/client/test_game_app.cpp
        unit/client/test_replay_viewer.cpp
        unit/client/test_gui_studio_home.cpp
        unit/client/test_gui_dock_workspace.cpp
        unit/client/test_gui_code_editor.cpp
        unit/client/test_gui_debugger.cpp
        "${PROJECT_SOURCE_DIR}/apps/client/studio/StudioApplication.cpp" # Studio 앱 (ADR-0260)
        "${PROJECT_SOURCE_DIR}/apps/client/ui/DebugPanels.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/PlayersPanel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/WorldPanel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/GamePanel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/studio/StudioHome.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/GuiStatsModel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/GuiInspectorModel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/GuiToolModel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/GuiContentModel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/studio/StudioShell.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/studio/EditChannel.cpp"
        "${PROJECT_SOURCE_DIR}/apps/client/ui/ScriptPanel.cpp") # 명령줄 (ClientOptions) · GameLaunch 는 게임 층 라이브러리에서 (ADR-0263)
    target_link_libraries(GenesyraTests PRIVATE GenesyraClientRuntime) # 게임 런타임 (APP-B-01, ADR-0248) — 앱과 같은 라이브러리
    target_link_libraries(GenesyraTests PRIVATE GenesyraClientGame) # 게임 앱 층 (APP-B-02, ADR-0250) — Player 화면 · 게임 UI 그리기 · 키 창
    # 클라이언트 테스트는 가짜 IFrameRenderer 를 쓴다 (ClientRenderer 는 게임 앱 층에 있지만 부르지 않는다)
endif()
target_link_libraries(GenesyraTests PRIVATE GenesyraFoundation GenesyraScript GenesyraGameUI GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraProcess GenesyraAppServices GenesyraUiHost GenesyraStudioGui sbx_imgui sbx_doctest sbx_test_hooks sbx_warnings)
target_link_libraries(GenesyraTests PRIVATE GenesyraIdeGui) # GenesyraIDE 서비스 · 화면 (ADR-0217)
target_link_libraries(GenesyraTests PRIVATE GenesyraHubGui) # GenesyraHub 서비스 · 화면 (ADR-0246)
if(TARGET GenesyraAppShell) # 앱 셸 (ImGuiLayer · 과도기 렌더 경로 — ADR-0217)
    target_link_libraries(GenesyraTests PRIVATE GenesyraAppShell)
endif()
# MSVC: 큰 시험 파일 (test_gui_dock_workspace.cpp — doctest SUBCASE · 람다가 많다) 은 RelWithDebInfo 에서 COFF 섹션 한도
# (65,279) 를 넘는다 → C1128. /bigobj 는 개체 파일 형식만 넓힌다 (코드 · 동작은 같다)
if(MSVC)
    target_compile_options(GenesyraTests PRIVATE /bigobj)
endif()
# GXML 시험 폼 → 빌드 때 C++ (UI-R2-02 — uihost::DocumentView 시험, cmake/SbxGxml.cmake). Python ≥ 3.11 이 없으면 그 시험이 빠진다
sbx_gxml_core(GenesyraTests NAME test_form
    MARKUP "${CMAKE_CURRENT_SOURCE_DIR}/data/gxml/test_form.gxml"
    STYLE "${CMAKE_CURRENT_SOURCE_DIR}/data/gxml/test_form.gcss"
    MODEL "${CMAKE_CURRENT_SOURCE_DIR}/data/gxml/test_form.model.json")
# 커밋된 테스트 데이터 (샘플 세이브 등). 빌드 폴더로 복사하지 않고 소스 트리에서 읽는다.
target_compile_definitions(GenesyraTests PRIVATE SBX_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
                                               SBX_CONTENT_DIR="${PROJECT_SOURCE_DIR}/content"
                                               SBX_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples"
                                               SBX_SDK_DIR="${PROJECT_SOURCE_DIR}/sdk"
                                               SBX_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
                                               SBX_SCRIPT_SOURCE_DIR="${PROJECT_SOURCE_DIR}/script")
# 프로세스 띄우기 · 끝내기 시험 (v0.8 ST-06-9 — spawnProcess) 이 진짜 서버를 띄운다
if(TARGET GenesyraServer)
    target_compile_definitions(GenesyraTests PRIVATE SBX_SERVER_EXE="$<TARGET_FILE:GenesyraServer>")
    add_dependencies(GenesyraTests GenesyraServer)
endif()

# 스위트별로 등록해 라벨로 고를 수 있게 한다
set(_sbx_suites foundation script ui uihost core ecs persist content project network server tools platform render editor ide hub game)
if(SBX_BUILD_CLIENT)
    list(APPEND _sbx_suites client)
endif()
# X11 창 (Phase 13B, ADR-0033): 실제 X 서버에 창을 만들고 합성 이벤트를 보낸다. xvfb-run 이 있으면 가상 화면에서,
# 없으면 지금 DISPLAY 에서 (없으면 케이스가 건너뛴다)
if(SBX_ENABLE_X11)
    find_package(X11 REQUIRED)
    target_sources(GenesyraTests PRIVATE unit/platform/test_x11_window.cpp)
    target_link_libraries(GenesyraTests PRIVATE X11::X11)
    find_program(SBX_XVFB_RUN xvfb-run)
    mark_as_advanced(SBX_XVFB_RUN)
    set(_sbx_x11_prefix "")
    if(SBX_XVFB_RUN)
        set(_sbx_x11_prefix "${SBX_XVFB_RUN}" -a -s "-screen 0 1280x800x24 -noreset")
    endif()
    add_test(NAME platform_x11 COMMAND ${_sbx_x11_prefix} $<TARGET_FILE:GenesyraTests> --test-suite=x11 --no-intro
                                       --no-version)
    set_tests_properties(platform_x11 PROPERTIES LABELS "platform" FAIL_REGULAR_EXPRESSION "test cases: +0 \\|"
                                                 RUN_SERIAL TRUE)
endif()
# macOS 창 (Phase 14B, ADR-0036): 실제 AppKit 창에 NSEvent 를 넘긴다 (Objective-C++). 화면이 없는 세션이면 건너뛴다.
if(APPLE)
    enable_language(OBJCXX)
    target_sources(GenesyraTests PRIVATE unit/platform/test_cocoa_window.mm)
    set_source_files_properties(unit/platform/test_cocoa_window.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(GenesyraTests PRIVATE "-framework AppKit" "-framework QuartzCore" "-framework CoreGraphics")
    add_test(NAME platform_cocoa COMMAND $<TARGET_FILE:GenesyraTests> --test-suite=cocoa --no-intro --no-version)
    set_tests_properties(platform_cocoa PROPERTIES LABELS "platform" FAIL_REGULAR_EXPRESSION "test cases: +0 \\|"
                                                   RUN_SERIAL TRUE)
endif()
# Wayland (Phase 13C, ADR-0034): xkb 입력 해석은 platform 스위트 (서버 없이), 창은 wayland 스위트 — weston 이 있으면 화면 없는
# 컴포지터(tools/wayland/run_headless.sh)에서, 없으면 지금 WAYLAND_DISPLAY 에서 (없으면 케이스가 건너뛴다)
if(SBX_ENABLE_WAYLAND)
    target_sources(GenesyraTests PRIVATE unit/platform/test_wayland_input.cpp unit/platform/test_wayland_window.cpp)
    find_program(SBX_WESTON weston)
    mark_as_advanced(SBX_WESTON)
    set(_sbx_wl_prefix "")
    if(SBX_WESTON)
        set(_sbx_wl_prefix sh "${PROJECT_SOURCE_DIR}/tools/wayland/run_headless.sh")
    endif()
    add_test(NAME platform_wayland COMMAND ${_sbx_wl_prefix} $<TARGET_FILE:GenesyraTests> --test-suite=wayland --no-intro
                                           --no-version)
    set_tests_properties(platform_wayland PROPERTIES LABELS "platform" FAIL_REGULAR_EXPRESSION "test cases: +0 \\|"
                                                     RUN_SERIAL TRUE)
    # libdecor cairo 플러그인(fontconfig · pango)의 전역 캐시 — ASan 빌드의 LeakSanitizer 가 보지 않게
    set(_sbx_wl_lsan "LSAN_OPTIONS=suppressions=${PROJECT_SOURCE_DIR}/tools/wayland/lsan.supp")
    set_tests_properties(platform_wayland PROPERTIES ENVIRONMENT "${_sbx_wl_lsan}")
endif()

foreach(suite IN ITEMS ${_sbx_suites})
    add_test(NAME unit_${suite} COMMAND GenesyraTests --test-suite=${suite} --no-intro --no-version)
    # 케이스가 0 개면 실패 (예: 스위트를 등록했는데 실행 파일이 옛것 — doctest 는 0 개도 성공으로 친다)
    set_tests_properties(unit_${suite} PROPERTIES LABELS "unit" FAIL_REGULAR_EXPRESSION "test cases: +0 \\|")
endforeach()
# 패키지 빌드의 임시 폴더 (.sbx-build-*) 를 세는 시험 (unit_project — 빌드 스냅숏) 과 패키지를 빌드하는 IDE 시험 (unit_ide "ide build" — ADR-0222)
# 이 함께 돌면 셈이 어긋난다 — 같이 돌리지 않는다 (-j 에서도)
set_tests_properties(unit_project unit_ide PROPERTIES RESOURCE_LOCK sbx_package_staging)
# GraphicsUI Dock 작업 공간 (ADR-0177 ~) — 스위트 이름에 빈칸이 있어 따로 등록한다 (unit_client 는 "client" 만 고른다)
if(SBX_BUILD_CLIENT)
    add_test(NAME unit_client_dock COMMAND GenesyraTests "--test-suite=graphics ui dock workspace" --no-intro --no-version)
    set_tests_properties(unit_client_dock PROPERTIES LABELS "unit" FAIL_REGULAR_EXPRESSION "test cases: +0 \\|")
endif()

# 복제 수렴 (08 12장 L3′): 서버 + 클라이언트, Loopback 과 Simulated(100 ms ± 20, 5 % 손실, 예산) — 수 초
add_test(NAME net_convergence COMMAND GenesyraTests --test-suite=net --no-intro --no-version)
set_tests_properties(net_convergence PROPERTIES LABELS "net" FAIL_REGULAR_EXPRESSION "test cases: +0 \\|")

# 속성 테스트 (참조 모델 대조). 단위 테스트보다 느리므로 라벨을 나눈다.
add_test(NAME property_ecs COMMAND GenesyraTests --test-suite=property --no-intro --no-version)
set_tests_properties(property_ecs PROPERTIES LABELS "property")

# ---------------------------------------------------------------------------
# GenesyraServer 실행 파일 스모크
# ---------------------------------------------------------------------------
if(TARGET GenesyraServer)
    add_test(NAME server_version COMMAND GenesyraServer --version)
    set_tests_properties(server_version PROPERTIES LABELS "unit;server"
        PASS_REGULAR_EXPRESSION "GenesyraServer ${PROJECT_VERSION} .*tick 30 Hz")

    add_test(NAME server_rejects_unknown_option COMMAND GenesyraServer --no-such-option)
    set_tests_properties(server_rejects_unknown_option PROPERTIES LABELS "unit;server" WILL_FAIL TRUE)

    # 충돌 보고 (v0.5 M1-T1) — 일부러 충돌 → 보고 묶음 · 덤프 · 민감정보 제거
    # v0.5 M1-T2: 콜스택 · 문맥 (월드를 연 뒤 충돌 — packs) · sbx report 목록 · 보기 (sbx 가 있으면)
    set(_sbx_report_arg "")
    if(TARGET sbx)
        set(_sbx_report_arg "-DSBX=$<TARGET_FILE:sbx>")
    endif()
    if(SBX_ENABLE_TEST_HOOKS) # --crash-test 는 시험 훅 (ADR-0216)
        add_test(NAME crash_report_server
            COMMAND "${CMAKE_COMMAND}" -DEXE=$<TARGET_FILE:GenesyraServer> -DAPP=GenesyraServer
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/crash_report_server"
                    "-DARGS=--world;ecosystem_small;--port;0;--owner-key;SECRETKEY123"
                    "-DCONTEXT=world;packs" ${_sbx_report_arg}
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/crash_report.cmake")
        set_tests_properties(crash_report_server PROPERTIES LABELS "unit;server" TIMEOUT 120)
    else() # 배포 구성 — 옵션이 없어야 한다 (모르는 옵션 = 실패 종료)
        add_test(NAME server_rejects_crash_test COMMAND GenesyraServer --crash-test)
        set_tests_properties(server_rejects_crash_test PROPERTIES LABELS "unit;server" WILL_FAIL TRUE)
    endif()

    add_test(NAME server_scenario_smoke COMMAND GenesyraServer --scenario random_walk_1k --ticks 60)
    set_tests_properties(server_scenario_smoke PROPERTIES LABELS "unit;server"
        PASS_REGULAR_EXPRESSION "tick 60 hash 0x[0-9a-f]+ entities [0-9]+")

    # Phase 9: 네트워크 서버가 월드를 30 TPS 로 돌리고 --ticks N --exit 에서 끝난다 (포트 0 = 빈 포트).
    add_test(NAME server_world_exit
        COMMAND GenesyraServer --world random_walk_1k --port 0 --ticks 60 --exit --log-level warn)
    set_tests_properties(server_world_exit PROPERTIES LABELS "unit;server"
        PASS_REGULAR_EXPRESSION "tick 60 hash 0x[0-9a-f]+ entities [0-9]+")
    # 게임 프로젝트 폴더를 연다 (v0.2 M1-T2): 매니페스트 · 팩 · 시작 월드 (tests/data/projects/minimal — 일시정지 아님)
    add_test(NAME server_project_exit
        COMMAND GenesyraServer --world "${PROJECT_SOURCE_DIR}/tests/data/projects/minimal" --port 0 --ticks 60 --exit
                --log-level info)
    set_tests_properties(server_project_exit PROPERTIES LABELS "unit;server"
        PASS_REGULAR_EXPRESSION "listening udp [^\n]* world Minimal workers [0-9]+.*tick 60 hash 0x[0-9a-f]+")
    # 프로젝트 서버의 세이브 폴더 기본값 = <프로젝트>/worlds (v0.2 M1-T5) — 로그로 확인 (저장은 unit_client 시험)
    add_test(NAME server_project_saves_root
        COMMAND GenesyraServer --world "${PROJECT_SOURCE_DIR}/tests/data/projects/minimal" --port 0 --ticks 5 --exit
                --log-level info)
    set_tests_properties(server_project_saves_root PROPERTIES LABELS "unit;server"
        PASS_REGULAR_EXPRESSION "세이브 폴더: [^\n]*projects/minimal[/\\\\]worlds \\(프로젝트의 worlds/\\)")
    # 검사 오류가 있는 프로젝트는 열지 않는다
    add_test(NAME server_project_invalid
        COMMAND GenesyraServer --world "${PROJECT_SOURCE_DIR}/tests/data/projects/bad_manifest" --port 0)
    set_tests_properties(server_project_invalid PROPERTIES LABELS "unit;server" WILL_FAIL TRUE)
    add_test(NAME server_world_bad_name COMMAND GenesyraServer --world no_such_world --port 0)
    set_tests_properties(server_world_bad_name PROPERTIES LABELS "unit;server" WILL_FAIL TRUE)
    if(TARGET sbx_net_probe)
        # 서버 + probe 두 프로세스, 실제 UDP (핸드셰이크 · 명령 3개 · 서버 통계)
        add_test(NAME net_server_probe_smoke
            COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DPROBE=$<TARGET_FILE:sbx_net_probe>
                    -DPORT=47791 -P "${CMAKE_CURRENT_SOURCE_DIR}/net/net_smoke.cmake")
        set_tests_properties(net_server_probe_smoke PROPERTIES LABELS "net" TIMEOUT 90)
        # 게임 프로젝트 서버 (v0.2 M1-T3): Welcome 이 게임 정체성(gameId · 버전 · 이름)을 싣는다 — 포트가 달라 같이 돌아도 된다
        add_test(NAME net_server_probe_project
            COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DPROBE=$<TARGET_FILE:sbx_net_probe>
                    -DPORT=47792 "-DWORLD=${PROJECT_SOURCE_DIR}/tests/data/projects/minimal" -DWORLD_NAME=Minimal
                    "-DGAME=게임 sandbox\\.minimal 0\\.1\\.0 \"Minimal\"" -P "${CMAKE_CURRENT_SOURCE_DIR}/net/net_smoke.cmake")
        set_tests_properties(net_server_probe_project PROPERTIES LABELS "net" TIMEOUT 90)
    endif()
endif()

# ---------------------------------------------------------------------------
# GenesyraClient 실행 파일 스모크 (Phase 6). --headless: OS 창 없이 앱 루프 — 모든 OS·CI 에서 돈다.
# 실제 창(Win32)은 수동 QA (docs/qa/MANUAL-QA.md Phase 6).
# GenesyraIDE (ADR-0217) — 클라이언트 없이 시작 · 프로젝트 · 파일 열기 (헤드리스 — 창 · GPU 없이 같은 frame)
# ---------------------------------------------------------------------------
# GenesyraHub (APP-E-01, ADR-0246) — 플랫폼 런처. 헤드리스: 읽기 · 판 · 행동 명령 (띄우지 않는다) · 설정 파일 그대로
if(TARGET GenesyraHub)
    add_test(NAME hub_version COMMAND GenesyraHub --version)
    set_tests_properties(hub_version PROPERTIES LABELS "unit;hub" PASS_REGULAR_EXPRESSION "GenesyraHub ${PROJECT_VERSION} ")
    add_test(NAME hub_rejects_unknown_option COMMAND GenesyraHub --no-such-option)
    set_tests_properties(hub_rejects_unknown_option PROPERTIES LABELS "unit;hub" WILL_FAIL TRUE)
    add_test(NAME hub_headless COMMAND GenesyraHub --headless --frames 30 --no-probe --log-level info)
    set_tests_properties(hub_headless PROPERTIES LABELS "unit;hub" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "GenesyraHub 끝: frames 30 · 갈래 프로그램")
    if(TARGET sbx)
        add_test(NAME hub_headless_actions
            COMMAND "${CMAKE_COMMAND}" -DHUB=$<TARGET_FILE:GenesyraHub> -DSBX=$<TARGET_FILE:sbx>
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/hub_headless" -P "${CMAKE_CURRENT_SOURCE_DIR}/project/hub_headless.cmake")
        set_tests_properties(hub_headless_actions PROPERTIES LABELS "unit;hub;content" TIMEOUT 300)
    endif()
endif()

if(TARGET GenesyraIDE)
    add_test(NAME ide_version COMMAND GenesyraIDE --version)
    set_tests_properties(ide_version PROPERTIES LABELS "unit;ide" PASS_REGULAR_EXPRESSION "GenesyraIDE ${PROJECT_VERSION} ")
    add_test(NAME ide_rejects_unknown_option COMMAND GenesyraIDE --no-such-option)
    set_tests_properties(ide_rejects_unknown_option PROPERTIES LABELS "unit;ide" WILL_FAIL TRUE)
    add_test(NAME ide_headless_no_project COMMAND GenesyraIDE --headless --frames 10 --log-level info)
    set_tests_properties(ide_headless_no_project PROPERTIES LABELS "unit;ide" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "GenesyraIDE 끝: frames 10 · 문서 0 · 제목 \"GenesyraIDE\"")
    add_test(NAME ide_headless_project COMMAND GenesyraIDE --headless --frames 30 --log-level info
             --project "${PROJECT_SOURCE_DIR}/samples/mana_regen" --open content/ecosystem/scripts/mana.ts)
    set_tests_properties(ide_headless_project PROPERTIES LABELS "unit;ide" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "GenesyraIDE 끝: frames 30 · 문서 1 · 제목 \"GenesyraIDE — mana_regen — mana.ts\" · 분석 1 · 진단 오류 0")
    # 설치 패키지 (.sandbox/packages/inventory) 를 import 하는 스크립트 — 월드 없이 검사 오류 0 (ADR-0218)
    # 저장소의 samples/stash 를 복사해 빈 캐시로 sbx install 한 뒤 연다 — 개발자가 설치해 둔 .sandbox 에 기대지 않는다 (CI 는 깨끗한 checkout)
    if(TARGET sbx)
        add_test(NAME ide_headless_installed_package
            COMMAND "${CMAKE_COMMAND}" -DIDE=$<TARGET_FILE:GenesyraIDE> -DSBX=$<TARGET_FILE:sbx> "-DSAMPLES=${PROJECT_SOURCE_DIR}/samples"
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/ide_installed_package" -P "${CMAKE_CURRENT_SOURCE_DIR}/project/ide_installed_package.cmake")
        set_tests_properties(ide_headless_installed_package PROPERTIES LABELS "unit;ide" TIMEOUT 300)
    endif()
    # Studio 가 IDE 를 띄울 때의 인자 (ADR-0235) — 그 파일의 줄 · 칸
    add_test(NAME ide_headless_open_line COMMAND GenesyraIDE --headless --frames 5 --log-level info
             --project "${PROJECT_SOURCE_DIR}/samples/mana_regen" --open content/ecosystem/scripts/mana.ts --line 3 --column 2)
    set_tests_properties(ide_headless_open_line PROPERTIES LABELS "unit;ide" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "문서: content/ecosystem/scripts/mana.ts:3")
    add_test(NAME ide_rejects_line_without_open COMMAND GenesyraIDE --headless --line 3)
    set_tests_properties(ide_rejects_line_without_open PROPERTIES LABELS "unit;ide" WILL_FAIL TRUE)
    add_test(NAME ide_headless_missing_project COMMAND GenesyraIDE --headless --frames 5 --project "${PROJECT_SOURCE_DIR}/no/such/dir")
    set_tests_properties(ide_headless_missing_project PROPERTIES LABELS "unit;ide" WILL_FAIL TRUE)
    # 사용자 설정 (ADR-0221) — 헤드리스는 --settings 를 줄 때만 (빌드 폴더의 파일 — 사용자 설정 폴더를 건드리지 않는다).
    # 프로젝트를 열면 최근 목록에 들어가고 끝날 때 저장한다
    add_test(NAME ide_headless_settings COMMAND GenesyraIDE --headless --frames 5 --log-level info
             --settings "${CMAKE_CURRENT_BINARY_DIR}/ide_headless_settings.json" --project "${PROJECT_SOURCE_DIR}/samples/mana_regen")
    set_tests_properties(ide_headless_settings PROPERTIES LABELS "unit;ide" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "설정: .*ide_headless_settings.json · 최근 프로젝트 [0-9]+")
    add_test(NAME ide_headless_no_settings COMMAND GenesyraIDE --headless --frames 3 --log-level info)
    set_tests_properties(ide_headless_no_settings PROPERTIES LABELS "unit;ide" TIMEOUT 60 PASS_REGULAR_EXPRESSION "설정: 없음 · 최근 프로젝트 0")
    add_test(NAME ide_settings_conflict COMMAND GenesyraIDE --settings x.json --no-settings)
    set_tests_properties(ide_settings_conflict PROPERTIES LABELS "unit;ide" WILL_FAIL TRUE)
endif()

# ---------------------------------------------------------------------------
if(TARGET GenesyraClient)
    add_test(NAME client_version COMMAND GenesyraClient --version)
    set_tests_properties(client_version PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "GenesyraClient ${PROJECT_VERSION} .*window (Win32|X11|Wayland|Wayland · X11|Cocoa|none), render (D3D12|Vulkan|Metal|none)")
    add_test(NAME client_rejects_unknown_option COMMAND GenesyraClient --no-such-option)
    set_tests_properties(client_rejects_unknown_option PROPERTIES LABELS "unit;client" WILL_FAIL TRUE)
    if(SBX_ENABLE_TEST_HOOKS) # --crash-test 는 시험 훅 (ADR-0216)
        add_test(NAME crash_report_client
            COMMAND "${CMAKE_COMMAND}" -DEXE=$<TARGET_FILE:GenesyraClient> -DAPP=GenesyraClient
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/crash_report_client"
                    "-DARGS=--headless;--connect;127.0.0.1:1;--owner-key;SECRETKEY123"
                    "-DCONTEXT=connect" ${_sbx_report_arg}
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/crash_report.cmake")
        set_tests_properties(crash_report_client PROPERTIES LABELS "unit;client" TIMEOUT 120)
    else() # 배포 구성 — 옵션이 없어야 한다
        add_test(NAME client_rejects_crash_test COMMAND GenesyraClient --headless --crash-test)
        set_tests_properties(client_rejects_crash_test PROPERTIES LABELS "unit;client" WILL_FAIL TRUE)
    endif()
    # 안전 모드 · 사용자 설정 (깨지면 옮김) · 새 버전 알림 (피드 파일) — v0.5 M1-T3
    add_test(NAME client_safe_mode
        COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraClient>
                "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/client_safe_mode"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/project/client_safe_mode.cmake")
    set_tests_properties(client_safe_mode PROPERTIES LABELS "unit;client" TIMEOUT 300)
    # GenesyraStudio (IDE-P13-01, ADR-0241) — 같은 앱 코드, 이름 · 게임 열기 거절
    if(TARGET GenesyraStudio)
        add_test(NAME studio_version COMMAND GenesyraStudio --version)
        set_tests_properties(studio_version PROPERTIES LABELS "unit;client" PASS_REGULAR_EXPRESSION "GenesyraStudio ${PROJECT_VERSION} ")
        add_test(NAME studio_rejects_player COMMAND GenesyraStudio --player --headless)
        set_tests_properties(studio_rejects_player PROPERTIES LABELS "unit;client" WILL_FAIL TRUE)
        # 기본 UI = GraphicsUI (ADR-0284) — 옵션 없이 띄우면 GraphicsUI 홈
        add_test(NAME studio_headless_smoke COMMAND GenesyraStudio --headless --frames 30 --fps 120)
        set_tests_properties(studio_headless_smoke PROPERTIES LABELS "unit;client"
            PASS_REGULAR_EXPRESSION "GraphicsUI 홈: 컴포넌트 [0-9]+.*GenesyraStudio 끝: frames 30 state Shutdown"
            FAIL_REGULAR_EXPRESSION "기존 UI 로:")
        # --ui imgui (ADR-0284) — UI-R10 까지 남는 기존 ImGui 홈 · 셸. GraphicsUI 화면을 만들면 FAIL
        add_test(NAME studio_imgui_home_headless COMMAND GenesyraStudio --headless --ui imgui --frames 30 --fps 120)
        set_tests_properties(studio_imgui_home_headless PROPERTIES LABELS "unit;client"
            PASS_REGULAR_EXPRESSION "GenesyraStudio 끝: frames 30 state Shutdown"
            FAIL_REGULAR_EXPRESSION "GraphicsUI 홈:;GraphicsUI 평균")
        add_test(NAME studio_imgui_world_headless
            COMMAND GenesyraStudio --headless --safe-mode --ui imgui --world ecosystem_small --frames 60 --fps 120)
        set_tests_properties(studio_imgui_world_headless PROPERTIES LABELS "unit;client"
            PASS_REGULAR_EXPRESSION "GenesyraStudio 끝: frames 60"
            FAIL_REGULAR_EXPRESSION "GraphicsUI 작업 공간")
        # --no-ui — UI 레이어가 없으면 GraphicsUI 를 묻지 않는다 (기본이 graphicsui 여도 "기존 UI 로" 경고 없음)
        add_test(NAME studio_no_ui_headless COMMAND GenesyraStudio --headless --no-ui --frames 10 --fps 120)
        set_tests_properties(studio_no_ui_headless PROPERTIES LABELS "unit;client"
            PASS_REGULAR_EXPRESSION "GenesyraStudio 끝: frames 10 state Shutdown"
            FAIL_REGULAR_EXPRESSION "UI 레이어가 없다")
    endif()
    # GenesyraClient 는 게임 (IDE-P14-01, ADR-0242) — 제작 옵션은 거절하고 GenesyraStudio 로 안내한다
    add_test(NAME client_rejects_studio_options COMMAND GenesyraClient --headless --new-project x --frames 5)
    set_tests_properties(client_rejects_studio_options PROPERTIES LABELS "unit;client" WILL_FAIL TRUE)
    add_test(NAME client_rejects_studio_options_message COMMAND GenesyraClient --headless --run-command studio.build)
    set_tests_properties(client_rejects_studio_options_message PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "GenesyraClient 는 게임이다 — 제작 옵션 \\(--run-command\\) 은 GenesyraStudio 로")
    add_test(NAME client_headless_smoke COMMAND GenesyraClient --headless --frames 30 --fps 120)
    set_tests_properties(client_headless_smoke PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "GenesyraClient 끝: frames 30 state Shutdown")
    # UI-R1 (ADR-0174): --ui graphicsui — Studio 홈을 GraphicsUI 호스트 · 화면 · 과도기 브리지로 (헤드리스: ImGui 레이어는 있고
    # 렌더러는 없다 — 배치 · 입력 · DisplayList · ImDrawList 까지). 실패해 기존 UI 로 돌아가면 FAIL
    add_test(NAME client_graphicsui_home_headless COMMAND GenesyraStudio --headless --ui graphicsui --frames 30 --fps 120) # Studio 화면 — ADR-0242
    set_tests_properties(client_graphicsui_home_headless PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "GraphicsUI 홈: 컴포넌트 [0-9]+ · 그리기 명령 [1-9][0-9]*.*GraphicsUI 평균 \\([0-9]+ 프레임\\).*버린 입력 0 · 작업자 오류 0.*GenesyraStudio 끝: frames 30 state Shutdown"
        FAIL_REGULAR_EXPRESSION "기존 UI 로:")
    # ADR-0179: --ui graphicsui 로 월드에 들어가면 ImGui 셸 대신 작업 공간 (장면 통과). --safe-mode — 사용자의 지금 레이아웃
    # (studio.json · studio/layouts) 을 읽지도 쓰지도 않는다 (그 이름의 프리셋에 따라 그룹 수가 달라진다)
    add_test(NAME client_graphicsui_world_headless
        COMMAND GenesyraStudio --headless --safe-mode --ui graphicsui --world ecosystem_small --frames 90 --fps 120)
    set_tests_properties(client_graphicsui_world_headless PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "GraphicsUI 작업 공간 \\(프로젝트 안 — 장면 통과, 그룹 4 · 패널 22\\).*GenesyraStudio 끝: frames 90"
        FAIL_REGULAR_EXPRESSION "작업 공간을 만들지 못했다")
    add_test(NAME client_ui_rejects_unknown COMMAND GenesyraClient --ui qt)
    set_tests_properties(client_ui_rejects_unknown PROPERTIES LABELS "unit;client" WILL_FAIL TRUE)
    # Phase 10B: --world 가 같은 프로세스의 서버(헤드리스는 프레임 안에서 — 프레임마다 1/60 초)에 접속해 첫 스냅숏을 받고
    # InWorld 로 들어가 그린다. 같은 dt 열이라 틱 수가 고정된다
    add_test(NAME client_local_world_headless
        COMMAND GenesyraClient --headless --world ecosystem_small --frames 60)
    set_tests_properties(client_local_world_headless PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "world ecosystem_small tick 28 개체 [1-9][0-9]* 스냅숏 [1-9][0-9]* \\(다시 맞춤 0\\)")
    add_test(NAME client_local_project_headless
        COMMAND GenesyraClient --headless --world "${PROJECT_SOURCE_DIR}/tests/data/projects/minimal" --frames 60)
    set_tests_properties(client_local_project_headless PROPERTIES LABELS "unit;client"
        PASS_REGULAR_EXPRESSION "world Minimal tick [1-9][0-9]* 개체 [0-9]+ 스냅숏 [1-9][0-9]* \\(다시 맞춤 0\\)")
    add_test(NAME client_world_bad_name COMMAND GenesyraClient --headless --world no_such_world --frames 5)
    set_tests_properties(client_world_bad_name PROPERTIES LABELS "unit;client" WILL_FAIL TRUE)
    # Phase 13B: 실제 X11 창 + (Vulkan 이 있으면) 렌더러로 월드를 그린다. 가상 화면이 있을 때만 (xvfb-run)
    if(SBX_ENABLE_X11 AND SBX_XVFB_RUN)
        add_test(NAME client_x11_world_smoke
            COMMAND "${SBX_XVFB_RUN}" -a -s "-screen 0 1280x800x24 -noreset"
                    $<TARGET_FILE:GenesyraClient> --world random_walk_1k --frames 90 --width 800 --height 500)
        set_tests_properties(client_x11_world_smoke PROPERTIES LABELS "client" RUN_SERIAL TRUE
            PASS_REGULAR_EXPRESSION "창 X11.*GenesyraClient 끝: frames 90 state Shutdown")
        if(SBX_LAVAPIPE_ICD)
            # 렌더러가 실제로 X11 창에 스왑체인을 만들었는가 (XCB 표면 — ADR-0170). 클라이언트는 렌더러가 없어도 끝까지 돌아
            # 프레임 수만으로는 그리기를 증명하지 못한다. 순서는 로그 순서 — 스왑체인 (렌더러 초기화) 이 "창 X11, 렌더러" 요약 줄보다 먼저
            set_tests_properties(client_x11_world_smoke PROPERTIES
                PASS_REGULAR_EXPRESSION "GraphicsSDK 스왑체인.*창 X11.*GenesyraClient 끝: frames 90 state Shutdown"
                FAIL_REGULAR_EXPRESSION "렌더러 없이 계속합니다"
                ENVIRONMENT "VK_DRIVER_FILES=${SBX_LAVAPIPE_ICD};VK_ICD_FILENAMES=${SBX_LAVAPIPE_ICD}")
            # UI-R1 (ADR-0174): 실제 X11 창 · lavapipe 스왑체인 위에서 GraphicsUI 홈 (과도기 경로 = ImGui 렌더러가 GPU 로 그린다)
            add_test(NAME client_x11_graphicsui_home
                COMMAND "${SBX_XVFB_RUN}" -a -s "-screen 0 1280x800x24 -noreset"
                        $<TARGET_FILE:GenesyraStudio> --ui graphicsui --frames 60 --width 800 --height 500) # Studio 화면 — ADR-0242
            set_tests_properties(client_x11_graphicsui_home PROPERTIES LABELS "client" RUN_SERIAL TRUE
                PASS_REGULAR_EXPRESSION "GraphicsSDK 스왑체인.*GraphicsUI 홈: 컴포넌트 [0-9]+.*GenesyraStudio 끝: frames 60 state Shutdown"
                FAIL_REGULAR_EXPRESSION "렌더러 없이 계속합니다;기존 UI 로:"
                ENVIRONMENT "VK_DRIVER_FILES=${SBX_LAVAPIPE_ICD};VK_ICD_FILENAMES=${SBX_LAVAPIPE_ICD}")
            # 자기 PNG 게임 (v0.6 M6-T9) — 패키지만 다른 폴더 · 빈 캐시로, 창 클라이언트 (렌더러) 가 그 그림을 올린다.
            # 렌더러가 있어야 하므로 lavapipe 가 있을 때만
            add_test(NAME project_own_png
                COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx>
                        "-DXVFB=${SBX_XVFB_RUN}" -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        "-DPNG=${PROJECT_SOURCE_DIR}/tests/data/assets/Hero_red_8x8.png"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_own_png"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_own_png.cmake")
            set_tests_properties(project_own_png PROPERTIES LABELS "client" RUN_SERIAL TRUE TIMEOUT 400
                PASS_REGULAR_EXPRESSION "project_own_png OK"
                ENVIRONMENT "VK_DRIVER_FILES=${SBX_LAVAPIPE_ICD};VK_ICD_FILENAMES=${SBX_LAVAPIPE_ICD}")
        endif()
    endif()
    # Phase 13C: 같은 월드를 Wayland 창으로 (weston headless). 렌더러는 Wayland 표면이 없어 (Graphics SDK — ADR-0170) 창 ·
    # 입력 · 프레임만 본다 ("렌더러 없이 계속합니다" 경고 뒤 계속)
    if(SBX_ENABLE_WAYLAND AND SBX_WESTON)
        add_test(NAME client_wayland_world_smoke
            COMMAND sh "${PROJECT_SOURCE_DIR}/tools/wayland/run_headless.sh"
                    $<TARGET_FILE:GenesyraClient> --platform wayland --world random_walk_1k --frames 90 --width 800
                    --height 500)
        set_tests_properties(client_wayland_world_smoke PROPERTIES LABELS "client" RUN_SERIAL TRUE
            PASS_REGULAR_EXPRESSION "창 Wayland.*GenesyraClient 끝: frames 90 state Shutdown" ENVIRONMENT "${_sbx_wl_lsan}")
        if(SBX_LAVAPIPE_ICD)
            set_tests_properties(client_wayland_world_smoke PROPERTIES ENVIRONMENT
                "${_sbx_wl_lsan};VK_DRIVER_FILES=${SBX_LAVAPIPE_ICD};VK_ICD_FILENAMES=${SBX_LAVAPIPE_ICD}")
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# 결정론 하네스 (docs/04-DETERMINISM.md 2장)
# ---------------------------------------------------------------------------
if(TARGET sbx_sim_check)
    # D1: 같은 입력 → 같은 해시 (두 월드를 나란히 돌려 매 체크포인트 비교)
    add_test(NAME det_random_walk_repeat
        COMMAND sbx_sim_check --scenario random_walk_1k --ticks 600 --repeat 2 --hash-every 30)
    # D4: 툴체인별 골든 (ADR-0012). 이 툴체인 항목이 없으면 종료 코드 3 → SKIP
    add_test(NAME det_random_walk_golden
        COMMAND sbx_sim_check --golden "${PROJECT_SOURCE_DIR}/tests/golden/random_walk_1k.json")
    # D2: 저장→로드한 월드가 저장하지 않은 월드와 끝까지 같은 해시 (Phase 4)
    add_test(NAME det_world_save_load
        COMMAND sbx_sim_check --scenario world_save_load --ticks 600 --save-at 250 --repeat 2
                --save-dir "${CMAKE_CURRENT_BINARY_DIR}/det_world_save_load")
    add_test(NAME det_random_walk_save_paused
        COMMAND sbx_sim_check --scenario random_walk_1k --ticks 420 --save-at 300
                --save-dir "${CMAKE_CURRENT_BINARY_DIR}/det_random_walk_save_paused")
    add_test(NAME det_world_save_load_golden
        COMMAND sbx_sim_check --golden "${PROJECT_SOURCE_DIR}/tests/golden/world_save_load.json")
    set_tests_properties(det_world_save_load_golden PROPERTIES SKIP_RETURN_CODE 3)
    set_tests_properties(det_world_save_load det_random_walk_save_paused det_world_save_load_golden
        PROPERTIES LABELS "det")

    # Phase 5A·5B: 생태계(감지·행동·상호작용·경로·충돌·생명 주기) — D1 + D2 (태그 표·Opaque render.sprite 를 지나는
    # 세이브 왕복) + D5 (경로 Job 의 Worker 0·1·8) + 골든
    add_test(NAME det_eco_lifecycle
        COMMAND sbx_sim_check --scenario eco_lifecycle --repeat 2 --save-at 900 --threads 0,1,8
                --save-dir "${CMAKE_CURRENT_BINARY_DIR}/det_eco_lifecycle")
    # Phase 5C: D3 — 시작 세이브 + 적용된 명령으로 기록한 리플레이를 재생해 같은 해시. 일시정지 편집(random_walk_1k)·
    # 지형 칠하기(world_save_load)·생태계(eco_lifecycle) 각각
    foreach(_rs IN ITEMS random_walk_1k world_save_load eco_lifecycle ecosystem_small edit_session)
        add_test(NAME det_replay_${_rs}
            COMMAND sbx_sim_check --scenario ${_rs} --ticks 600 --replay-roundtrip
                    --replay-dir "${CMAKE_CURRENT_BINARY_DIR}/det_replay_${_rs}")
        set_tests_properties(det_replay_${_rs} PROPERTIES LABELS "det"
            PASS_REGULAR_EXPRESSION "리플레이 일치 \\(D3\\)")
    endforeach()
    # Phase 12D: edit_session (두 사람의 편집 명령 로그 — 월드 오버레이가 든 세이브 왕복) — D1 + D2 + D5. D3 은 위 det_replay_
    add_test(NAME det_edit_session
        COMMAND sbx_sim_check --scenario edit_session --repeat 2 --save-at 300 --threads 0,1,8
                --save-dir "${CMAKE_CURRENT_BINARY_DIR}/det_edit_session")
    set_tests_properties(det_edit_session PROPERTIES LABELS "det")
    # Phase 5C: ecosystem_small (보충 없는 생태계) — D1 + D2 + D5 + 골든
    add_test(NAME det_ecosystem_small
        COMMAND sbx_sim_check --scenario ecosystem_small --repeat 2 --save-at 450 --threads 0,1,8
                --save-dir "${CMAKE_CURRENT_BINARY_DIR}/det_ecosystem_small")
    add_test(NAME det_ecosystem_small_golden
        COMMAND sbx_sim_check --golden "${PROJECT_SOURCE_DIR}/tests/golden/ecosystem_small.json")
    set_tests_properties(det_ecosystem_small_golden PROPERTIES SKIP_RETURN_CODE 3)
    set_tests_properties(det_ecosystem_small det_ecosystem_small_golden PROPERTIES LABELS "det")
    # 밸런스 (16 Phase 5 완료 조건): ecosystem_survival 18,000틱, 시드 1·2·3 에서 세 종 공존.
    # 최적화 빌드에서만 등록한다 (Debug 에서는 수 분 이상 걸린다). 라벨 balance — 빠른 실행은 ctest -LE balance
    foreach(_seed IN ITEMS 1 2 3)
        add_test(NAME balance_ecosystem_survival_${_seed} CONFIGURATIONS Release RelWithDebInfo
            COMMAND sbx_sim_check --scenario ecosystem_survival --seed ${_seed} --hash-every 1000 --threads 1
                    --require-prefabs eco.grass,eco.rabbit,eco.wolf)
        set_tests_properties(balance_ecosystem_survival_${_seed} PROPERTIES LABELS "balance" TIMEOUT 900)
    endforeach()
    add_test(NAME det_eco_lifecycle_golden
        COMMAND sbx_sim_check --golden "${PROJECT_SOURCE_DIR}/tests/golden/eco_lifecycle.json")
    set_tests_properties(det_eco_lifecycle_golden PROPERTIES SKIP_RETURN_CODE 3)
    set_tests_properties(det_eco_lifecycle det_eco_lifecycle_golden PROPERTIES LABELS "det")

    # 콘텐츠 검증기 (11 8장) — 저장소의 팩은 오류·경고 0 이어야 한다
    add_test(NAME content_eco_validate COMMAND sbx_sim_check --validate-content eco)
    set_tests_properties(content_eco_validate PROPERTIES LABELS "content"
        PASS_REGULAR_EXPRESSION "콘텐츠 검증: 오류 0, 경고 0")

    # 하네스 자체 시험: 일부러 만든 차이를 잡아 엔티티·필드까지 좁혀야 한다
    add_test(NAME det_harness_selftest
        COMMAND sbx_sim_check --ticks 90 --repeat 2 --inject-divergence 40)
    set_tests_properties(det_harness_selftest PROPERTIES
        PASS_REGULAR_EXPRESSION "불일치 \\(D1\\): tick 60.*core\\.transform\\.position")
    set_tests_properties(det_random_walk_repeat det_random_walk_golden det_harness_selftest
        PROPERTIES LABELS "det")
    set_tests_properties(det_random_walk_golden PROPERTIES SKIP_RETURN_CODE 3)
endif()

# ---------------------------------------------------------------------------
# sbx — 게임 프로젝트 도구 (v0.2 M1, 18-PLATFORM 5장 · ADR-0040 · 0043)
# ---------------------------------------------------------------------------
if(TARGET sbx)
    # 커밋된 최소 프로젝트는 오류 · 경고 0 이고 시작 월드가 열린다
    add_test(NAME project_minimal_validate
        COMMAND sbx check "${PROJECT_SOURCE_DIR}/tests/data/projects/minimal")
    set_tests_properties(project_minimal_validate PROPERTIES LABELS "content"
        PASS_REGULAR_EXPRESSION "프로젝트 검사: 오류 0, 경고 0 [^\n]*시작 월드 열림")
    # 깨진 매니페스트는 종료 코드 1 과 규칙 이름으로 실패해야 한다
    add_test(NAME project_bad_manifest_rejected
        COMMAND sbx check "${PROJECT_SOURCE_DIR}/tests/data/projects/bad_manifest")
    set_tests_properties(project_bad_manifest_rejected PROPERTIES LABELS "content" WILL_FAIL TRUE)
    add_test(NAME project_bad_manifest_message
        COMMAND sbx check "${PROJECT_SOURCE_DIR}/tests/data/projects/bad_manifest")
    set_tests_properties(project_bad_manifest_message PROPERTIES LABELS "content"
        PASS_REGULAR_EXPRESSION "sandbox\\.project\\.json:/gameId: 오류 P2[^\n]*\n.*프로젝트 검사: 오류 [1-9]")
    # 새 프로젝트: 빈 월드 템플릿 · 시나리오 템플릿 (서버로 몇 틱까지) — 빌드 폴더 안에 만들고 지운다
    add_test(NAME project_new_empty
        COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_new_empty"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_new.cmake")
    set_tests_properties(project_new_empty PROPERTIES LABELS "content" TIMEOUT 120)
    # 플랫폼 명령줄 genesyra (APP-E-03, ADR-0245) — sbx 명령 · publish 서비스 없음 · run / open 명령줄 · 분리된 서버 start · list · stop
    if(TARGET genesyra)
        add_test(NAME genesyra_cli
            COMMAND "${CMAKE_COMMAND}" -DSANDBOX=$<TARGET_FILE:genesyra> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/genesyra_cli"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/genesyra_cli.cmake")
        set_tests_properties(genesyra_cli PROPERTIES LABELS "content;server" TIMEOUT 300)
    endif()
    # 판이 섞인 설치 (APP-F-02, ADR-0265) — genesyra version · Hub 가 형식 판 (프로토콜) 이 다른 프로그램 · 옛 빌드를 알아챈다.
    # 가짜 프로그램 sbx_version_stub 은 이 시험만 쓴다 (엔진을 링크하지 않는다)
    if(TARGET genesyra AND TARGET GenesyraClient)
        add_executable(sbx_version_stub stub/version_stub.cpp)
        target_link_libraries(sbx_version_stub PRIVATE sbx_warnings)
        set(_sbx_compat_hub "")
        if(TARGET GenesyraHub)
            set(_sbx_compat_hub "-DHUB=$<TARGET_FILE:GenesyraHub>")
        endif()
        add_test(NAME version_compat
            COMMAND "${CMAKE_COMMAND}" -DSANDBOX=$<TARGET_FILE:genesyra> -DSERVER=$<TARGET_FILE:GenesyraServer>
                    -DCLIENT=$<TARGET_FILE:GenesyraClient> -DSTUB=$<TARGET_FILE:sbx_version_stub> ${_sbx_compat_hub}
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/version_compat"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/version_compat.cmake")
        set_tests_properties(version_compat PROPERTIES LABELS "unit;hub" TIMEOUT 120)
    endif()
    # 프로그램마다 --version-json (APP-F-02) — 한 줄, 이름 · 판 · Core 형식, 서버와 이야기하는 프로그램은 protocol 도
    foreach(_sbx_prog GenesyraHub GenesyraClient GenesyraStudio GenesyraIDE GenesyraServer sbx genesyra)
        if(TARGET ${_sbx_prog})
            set(_sbx_vj "^\\{\"schema\":1,\"program\":\"${_sbx_prog}\",\"version\":\"${PROJECT_VERSION}\",.*\"formats\":\\{\"sim\":[0-9]+,\"bytecode\":[0-9]+")
            if(_sbx_prog MATCHES "^Genesyra(Client|Studio|Server)$")
                string(APPEND _sbx_vj ".*\"protocol\":[0-9]+\\}\\}")
            endif()
            add_test(NAME version_json_${_sbx_prog} COMMAND ${_sbx_prog} --version-json)
            set_tests_properties(version_json_${_sbx_prog} PROPERTIES LABELS "unit" TIMEOUT 60 PASS_REGULAR_EXPRESSION "${_sbx_vj}")
        endif()
    endforeach()
    # Studio 홈의 새 프로젝트 (v0.8 M6-T1 — 28 3장 G1): 헤드리스 클라이언트의 명령 studio.new-project → InWorld → sbx check 0 · 0
    if(TARGET GenesyraClient)
        add_test(NAME studio_new_project
            COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DSBX=$<TARGET_FILE:sbx>
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_new_project"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_new_project.cmake")
        set_tests_properties(studio_new_project PROPERTIES LABELS "content;client" TIMEOUT 300)
        # Studio 빌드 (v0.8 M6-T3 — 28 G8): 명령 studio.build (일꾼) → 패키지 · A8 경고 → 빈 캐시에서 sbx check → 누락 에셋 A6
        add_test(NAME studio_build
            COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DSBX=$<TARGET_FILE:sbx>
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_build"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_build.cmake")
        set_tests_properties(studio_build PROPERTIES LABELS "content;client" TIMEOUT 600)
        # 자동 저장 · 크래시 복구 (v0.8 M6-T7 — 28 3장 "복구", 24 D3): 강제 종료 → --recover → 같은 tick · 해시의 세이브 → 깨끗하면 제안 없음
        if(SBX_ENABLE_TEST_HOOKS) # --abort-after-autosaves 는 시험 훅 (ADR-0216)
            add_test(NAME studio_recovery
                COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DSBX=$<TARGET_FILE:sbx>
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_recovery"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_recovery.cmake")
            set_tests_properties(studio_recovery PROPERTIES LABELS "content;client" TIMEOUT 900)
        endif()
        # 레이아웃 · Studio 설정 (v0.8 M6-T6 — 25 4장): 저장한 배치 → 적용 · 꺼내기 왕복 · 기억 · 기본 배치로 · 깨진 ini · 안전 모드
        add_test(NAME studio_layout
            COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DSBX=$<TARGET_FILE:sbx>
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_layout"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_layout.cmake")
        set_tests_properties(studio_layout PROPERTIES LABELS "content;client" TIMEOUT 900)
        # Studio 시험 층 (v0.8 NG-07 — 28 3.1): 층 2 흐름 E2E (새 프로젝트 → 가져오기 → 빌드 → 패키지 플레이)
        add_test(NAME studio_flow_e2e
            COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DPLAYER=$<TARGET_FILE:GenesyraClient> -DSBX=$<TARGET_FILE:sbx>
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_flow_e2e"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_flow_e2e.cmake")
        set_tests_properties(studio_flow_e2e PROPERTIES LABELS "content;client" TIMEOUT 900)
        # v0.10 통합 시험 NG-18 (ADR-0147): 버튼 · 판 게임 — 생성 (board) → UI (sbx ui) → 스크립트 → 저장 → 실행 → 재실행 → 패키지
        if(TARGET GenesyraServer)
            add_test(NAME ng18_board_flow
                COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraClient> -DSTUDIO=$<TARGET_FILE:GenesyraStudio>
                        -DSERVER=$<TARGET_FILE:GenesyraServer>
                        -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/ng18_board_flow"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/ng18_board_flow.cmake")
            set_tests_properties(ng18_board_flow PROPERTIES LABELS "content;client" TIMEOUT 900
                                 PASS_REGULAR_EXPRESSION "ng18_board_flow OK")
        endif()
        # 층 3 GUI smoke — 실제 창 · 렌더러 (Windows D3D12 WARP). CI 또는 SBX_GUI_TESTS=1 일 때만 창을 띄우고, 아니면 "건너뜀" (SKIPPED)
        if(WIN32)
            add_test(NAME studio_gui_smoke
                COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DSBX=$<TARGET_FILE:sbx>
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_gui_smoke"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_gui_smoke.cmake")
            set_tests_properties(studio_gui_smoke PROPERTIES LABELS "client;gui" TIMEOUT 600
                                 SKIP_REGULAR_EXPRESSION "studio_gui_smoke: 건너뜀")
        endif()
        # Player 모드 (v0.8 NG-03 — 25 12장): --play · 경로 하나 (파일 연결) · 최근 게임 · 열지 못하는 파일의 사람 말 (2)
        add_test(NAME player_mode
            COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraClient> -DSBX=$<TARGET_FILE:sbx>
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/player_mode"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/player_mode.cmake")
        set_tests_properties(player_mode PROPERTIES LABELS "content;client" TIMEOUT 600)
        # 기록 · 보고 묶음 (v0.8 M5-T3 — 20 4장 · 7.1): 서버 · 클라이언트 자동 플레이 --record → 재생 같음 · 보고 묶음 replay/ · 결속 · 있는 이름
        if(TARGET GenesyraServer)
            add_test(NAME replay_record
                COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraClient> -DSERVER=$<TARGET_FILE:GenesyraServer>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLES=${PROJECT_SOURCE_DIR}/samples"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/replay_record"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/replay_record.cmake")
            set_tests_properties(replay_record PROPERTIES LABELS "content;client;net" TIMEOUT 900)
        endif()
        # 리플레이 뷰어 (v0.8 M5-T1 — 20 4장): sim_check 기록 → --replay 끝 줄 · 일치 → 바꾼 기록 1 → 기록 아님 2 → 다른 게임 1
        if(TARGET sbx_sim_check)
            add_test(NAME client_replay
                COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraClient> -DSIMCHECK=$<TARGET_FILE:sbx_sim_check>
                        -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/client_replay"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/client_replay.cmake")
            set_tests_properties(client_replay PROPERTIES LABELS "content;client" TIMEOUT 600)
        endif()
        # 테스트 세션 (v0.8 ST-06-9 — 25 3장): Studio 가 서버 + 2 헤드리스 클라이언트를 프로세스로 · 흉내 · 모두 스스로 끝 (서버가 있을 때)
        if(TARGET GenesyraServer)
            add_test(NAME studio_test_session
                COMMAND "${CMAKE_COMMAND}" -DCLIENT=$<TARGET_FILE:GenesyraStudio> -DSBX=$<TARGET_FILE:sbx>
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/studio_test_session" -DPORT=47913
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/studio_test_session.cmake")
            set_tests_properties(studio_test_session PROPERTIES LABELS "content;client;net" TIMEOUT 600)
        endif()
    endif()
    if(TARGET GenesyraServer)
        add_test(NAME project_new_from_scenario
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_new_eco"
                    -DFROM=ecosystem_small -DSERVER=$<TARGET_FILE:GenesyraServer> -DTICKS=30
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_new.cmake")
        set_tests_properties(project_new_from_scenario PROPERTIES LABELS "content" TIMEOUT 180)
        # 게임 모드 프로젝트 → 검사 → 서버 --start-game (v0.2 M2-T3)
        add_test(NAME project_game_start
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_game"
                    -DSERVER=$<TARGET_FILE:GenesyraServer> -DTICKS=60
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_game.cmake")
        set_tests_properties(project_game_start PROPERTIES LABELS "content" TIMEOUT 180)
        # 데모 모드 "토끼 지키기" — sbx new --mode eco.protect → 검사 → 서버 --start-game (v0.2 M3-T3)
        add_test(NAME project_demo_protect
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_demo"
                    -DSERVER=$<TARGET_FILE:GenesyraServer> -DTICKS=150
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_demo.cmake")
        set_tests_properties(project_demo_protect PROPERTIES LABELS "content" TIMEOUT 180)
        # 게임 패키지 — sbx build (두 번 같은 바이트) → sbx check → 서버 --world <패키지>, 고친 패키지 거절 (v0.2 M5-T2)
        add_test(NAME project_package
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_package"
                    -DSERVER=$<TARGET_FILE:GenesyraServer> -DTICKS=60
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_package.cmake")
        set_tests_properties(project_package PROPERTIES LABELS "content" TIMEOUT 180)
        # 프로젝트 에셋 — sbx asset import · newid, build 형식 3, A2 · A3 (v0.6 M6-T9 · NG-12)
        add_test(NAME project_assets
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_assets"
                    -DSERVER=$<TARGET_FILE:GenesyraServer>
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_assets.cmake")
        set_tests_properties(project_assets PROPERTIES LABELS "content" TIMEOUT 180 PASS_REGULAR_EXPRESSION "project_assets OK")
        # 패키지 설치 — sbx add · install (잠금 그대로) · remove, 고친 설치 거절 (v0.4 M3-T3, ADR-0073)
        add_test(NAME project_install
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_install"
                    -DSERVER=$<TARGET_FILE:GenesyraServer> -DTICKS=30
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_install.cmake")
        set_tests_properties(project_install PROPERTIES LABELS "content" TIMEOUT 180)
        # 진단 — sbx doctor 가 다른 엔진 범위 · 빠진 설치 · 깨진 패키지를 문장으로 (v0.5 M1-T2)
        add_test(NAME project_doctor
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_doctor"
                    "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/rabbit_guard" "-DSTASH=${PROJECT_SOURCE_DIR}/samples/stash"
                    "-DPACKAGES=${PROJECT_SOURCE_DIR}/samples/packages"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_doctor.cmake")
        set_tests_properties(project_doctor PROPERTIES LABELS "content" TIMEOUT 300)
        # 배포 묶음 — zip · SHA-256 → 다른 폴더에 풀어 서버 · sbx · 클라이언트가 옆의 content/ 로 돈다 (v0.5 M1-T4)
        set(_sbx_release_client_arg "")
        if(TARGET GenesyraClient)
            set(_sbx_release_client_arg "-DCLIENT=$<TARGET_FILE:GenesyraClient>")
        endif()
        set(_sbx_release_ide_arg "")
        if(TARGET GenesyraIDE) # 묶음의 GenesyraIDE (IDE-P15-01)
            set(_sbx_release_ide_arg "-DIDE=$<TARGET_FILE:GenesyraIDE>")
        endif()
        if(TARGET GenesyraStudio) # 묶음의 GenesyraStudio (IDE-P13-01)
            list(APPEND _sbx_release_ide_arg "-DSTUDIO=$<TARGET_FILE:GenesyraStudio>")
        endif()
        if(TARGET genesyra) # 묶음의 genesyra (APP-E-03)
            list(APPEND _sbx_release_ide_arg "-DCLI=$<TARGET_FILE:genesyra>")
        endif()
        if(TARGET GenesyraHub) # 묶음의 GenesyraHub (APP-E-01)
            list(APPEND _sbx_release_ide_arg "-DHUB=$<TARGET_FILE:GenesyraHub>")
        endif()
        add_test(NAME release_bundle
            COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/release_bundle"
                    "-DVERSION=${PROJECT_VERSION}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DSBX=$<TARGET_FILE:sbx>
                    ${_sbx_release_client_arg} ${_sbx_release_ide_arg}
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/release_bundle.cmake")
        set_tests_properties(release_bundle PROPERTIES LABELS "content" TIMEOUT 600)
        # 프로그램별 배포 묶음 (APP-F-01, ADR-0264) — 종류마다 실행 파일 · 데이터가 정확히 그것뿐 · 묶음 안에서 돈다 · 한 곳에 풀면 합쳐진다
        add_test(NAME release_components
            COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/release_components"
                    "-DVERSION=${PROJECT_VERSION}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DSBX=$<TARGET_FILE:sbx>
                    ${_sbx_release_client_arg} ${_sbx_release_ide_arg}
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/release_components.cmake")
        set_tests_properties(release_components PROPERTIES LABELS "content" TIMEOUT 600)
        # 플랫폼 통합 시나리오 (APP-G-01) — 묶음 여섯을 합친 새 설치 · 빈 사용자 폴더에서 create → Studio · 테스트 세션 → IDE → package →
        # 분리 서버 · 접속 → 플레이 → Hub 가 띄우고 먼저 끝남, 프로젝트 · 설치 폴더 바이트 그대로
        if(TARGET GenesyraHub AND TARGET GenesyraClient AND TARGET GenesyraStudio AND TARGET GenesyraIDE AND TARGET genesyra)
            add_test(NAME platform_e2e
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/platform_e2e"
                        "-DVERSION=${PROJECT_VERSION}" -DPORT=47937 -DHUB=$<TARGET_FILE:GenesyraHub>
                        -DCLIENT=$<TARGET_FILE:GenesyraClient> -DSTUDIO=$<TARGET_FILE:GenesyraStudio> -DIDE=$<TARGET_FILE:GenesyraIDE>
                        -DSERVER=$<TARGET_FILE:GenesyraServer> -DSBX=$<TARGET_FILE:sbx> -DCLI=$<TARGET_FILE:genesyra>
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/platform_e2e.cmake")
            set_tests_properties(platform_e2e PROPERTIES LABELS "content;client;net;hub" TIMEOUT 900)
        endif()
        # Technical Alpha A → B (v0.5 M7-T6) — A 의 프로젝트 (스크립트 + 의존 패키지) 에서 .sbpkg 하나만 B 에게, B 는 배포 묶음 엔진 ·
        # 빈 사용자 폴더 · 다른 작업 폴더로 같은 게임 결과 (WorldHash)
        add_test(NAME tech_alpha_e2e
            COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/tech_alpha_e2e"
                    "-DVERSION=${PROJECT_VERSION}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DSBX=$<TARGET_FILE:sbx>
                    ${_sbx_release_client_arg}
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/tech_alpha_e2e.cmake")
        set_tests_properties(tech_alpha_e2e PROPERTIES LABELS "content" TIMEOUT 600)
        # 게임 템플릿 — samples/ 의 template.json 마다 sbx new --template → check (경고 0) → test → build (v0.10 M6-T2)
        add_test(NAME project_templates
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DSAMPLES=${PROJECT_SOURCE_DIR}/samples"
                    "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_templates" "-DEXPECT=minigame;board;survival;physics"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_templates.cmake")
        set_tests_properties(project_templates PROPERTIES LABELS "content" TIMEOUT 900 PASS_REGULAR_EXPRESSION "project_templates OK")
        # 패키지 틀 · 프로젝트 시험 — sbx new --pack · add · test (v0.4 M4-T2)
        add_test(NAME project_pack
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_pack"
                    "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/rabbit_guard"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_pack.cmake")
        set_tests_properties(project_pack PROPERTIES LABELS "content" TIMEOUT 600)
        # 깨끗한 머신 재현 — 다른 폴더 · 빈 캐시 · 같은 잠금 → 같은 game digest (v0.4 M5-T1)
        add_test(NAME project_reproduce
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/project_reproduce"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/project_reproduce.cmake")
        set_tests_properties(project_reproduce PROPERTIES LABELS "content" TIMEOUT 300)
        # 데모 미니게임 자동 플레이 — 헤드리스 서버 = 로컬 플레이, expect 그대로 (v0.2 M6-T1)
        if(TARGET GenesyraClient)
            add_test(NAME sample_playthrough
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/rabbit_guard"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_playthrough"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_playthrough PROPERTIES LABELS "content" TIMEOUT 600)
            # 스크립트 데모 (v0.3 M6-T1) — 스크립트 컴포넌트 · 시스템 · client 시스템, 헤드리스 서버 = 로컬 플레이 (프로젝트 · 패키지)
            add_test(NAME sample_mana_regen
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/mana_regen"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_mana_regen" "-DRESULT_MATCH=게임 없음 · tick 1801"
                        "-DSERVER_MATCH=스크립트 eco.mana.regen: 호출 120 · 트랩 0"
                        "-DCLIENT_MATCH=클라이언트 스크립트 eco.mana.hud: 호출 [0-9]+ · 트랩 0"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_mana_regen PROPERTIES LABELS "content" TIMEOUT 600)
            # 스크립트 보드게임 템플릿 (v0.10 M6-T2 — board) — 신호 · 월드 상태 · 서버 규칙 · client HUD, 서버 = 로컬 플레이
            add_test(NAME sample_tictactoe
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/tictactoe"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_tictactoe" "-DRESULT_MATCH=게임 Finished · win"
                        "-DCLIENT_MATCH=클라이언트 스크립트 ttt.hud: 호출 [0-9]+ · 트랩 0"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_tictactoe PROPERTIES LABELS "content" TIMEOUT 600)
            # 생존 템플릿 (v0.10 M6-T2 — survival) — 스크립트 타이머 파도 · 생명 규칙 · 행동 · client HUD, 서버 = 로컬 플레이
            add_test(NAME sample_campfire
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/campfire"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_campfire" "-DRESULT_MATCH=게임 Finished · win"
                        "-DCLIENT_MATCH=클라이언트 스크립트 camp.hud: 호출 [0-9]+ · 트랩 0"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_campfire PROPERTIES LABELS "content" TIMEOUT 600)
            # v0.11 통합 시험 NG-19 (ADR-0154) — 물리 앞 스크립트 · 물리 명령 · 트리거 · 충돌 이벤트 · client 소리 · 그리기,
            # 헤드리스 서버 (오디오 장치 없음) = 로컬 플레이 (Null 오디오) = 패키지
            add_test(NAME sample_orbs
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/orbs"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_orbs" "-DRESULT_MATCH=게임 Finished · win"
                        "-DSERVER_MATCH=스크립트 orb.game: 호출 [0-9]+ · 트랩 0"
                        "-DCLIENT_MATCH=클라이언트 스크립트 orb.fx: 호출 [0-9]+ · 트랩 0"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_orbs PROPERTIES LABELS "content" TIMEOUT 600)
            # v0.12 통합 시험 NG-20 (ADR-0165) — 타일맵 · Prefab 변형 · 2D 애니메이션 · 게임패드 바인딩 · 물리 앞 스크립트 · 트리거,
            # 헤드리스 서버 = 로컬 플레이 (추출이 타일 · 애니메이션을 돈다) = 패키지. 제작 흐름 · 저장 · 리플레이는 unit (test_v012_integration)
            add_test(NAME sample_dungeon
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/dungeon"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_dungeon" "-DRESULT_MATCH=게임 Finished · win"
                        "-DSERVER_MATCH=스크립트 dun.game: 호출 [0-9]+ · 트랩 0"
                        "-DCLIENT_MATCH=클라이언트 스크립트 dun.fx: 호출 [0-9]+ · 트랩 0"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_dungeon PROPERTIES LABELS "content" TIMEOUT 600)
            # 오목 (v0.13 M7-T1 — v0.12 dogfood, ADR-0166) — 서버 규칙 · client HUD · 그리기 · 다시 하기 단추, 서버 = 로컬 = 패키지
            add_test(NAME sample_omok
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/omok"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_omok" "-DRESULT_MATCH=게임 Finished · win"
                        "-DSERVER_MATCH=스크립트 omok.rules: 호출 [0-9]+ · 트랩 0"
                        "-DCLIENT_MATCH=클라이언트 스크립트 omok.hud: 호출 [0-9]+ · 트랩 0"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_omok PROPERTIES LABELS "content" TIMEOUT 600)
            # 노코드 HUD 데모 (v0.13 M7-T2) — 스크립트 0 (sbx check), rabbit_guard 규칙 + 데이터 HUD, 서버 = 로컬 = 패키지
            add_test(NAME sample_hud_guard
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLE=${PROJECT_SOURCE_DIR}/samples/hud_guard"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_hud_guard" "-DRESULT_MATCH=게임 Finished · win" -DNO_SCRIPTS=ON
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake")
            set_tests_properties(sample_hud_guard PROPERTIES LABELS "content" TIMEOUT 600)
            # 패키지 데모 (v0.4 M6-T1) — 다른 폴더 · 빈 캐시에서 sbx install → sbx test → 서버 = 로컬 플레이 (프로젝트 · 패키지)
            add_test(NAME sample_stash
                COMMAND "${CMAKE_COMMAND}" -DSERVER=$<TARGET_FILE:GenesyraServer> -DCLIENT=$<TARGET_FILE:GenesyraClient>
                        -DSBX=$<TARGET_FILE:sbx> "-DSAMPLES=${PROJECT_SOURCE_DIR}/samples"
                        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sample_stash"
                        "-DPLAYTHROUGH=${CMAKE_CURRENT_SOURCE_DIR}/project/sample_playthrough.cmake"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sample_package.cmake")
            set_tests_properties(sample_stash PROPERTIES LABELS "content" TIMEOUT 600)
        endif()
        # 표준 라이브러리 예제 (v0.5 M8-T9) — 인벤토리 · RTS 유닛 AI · 보드게임 AI 스크립트, sbx test (검사 경고 0 · 자동 플레이)
        add_test(NAME sample_stdlib_tour
            COMMAND "${CMAKE_COMMAND}" -DSBX=$<TARGET_FILE:sbx> "-DPROJECT=${PROJECT_SOURCE_DIR}/samples/stdlib_tour"
                    "-DMATCHES=오류 0, 경고 0;판 6x6: 닿는 칸 28 · 최소 수 10;기술 차례 0>1>2>4>3;가방 t300: 물약 6 · 보석 1 · 화살 24;RTS t300: 경로 요청 5 · 적 없음 0;시험: 통과 1 · 실패 0"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/project/sbx_test_sample.cmake")
        set_tests_properties(sample_stdlib_tour PROPERTIES LABELS "content" TIMEOUT 300)
    endif()
endif()

# ---------------------------------------------------------------------------
# 아키텍처 경계 (docs/01-ARCHITECTURE.md 2.2)
# ---------------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    # 실제 소스 트리: 위반 0건이어야 한다.
    # -X utf8: Windows 의 cp949 콘솔에서 메시지 출력이 죽던 문제 (스크립트도 출력 인코딩을 UTF-8 로 고정한다)
    add_test(
            NAME arch_include_lint
            COMMAND ${Python3_EXECUTABLE}
            -X utf8
            ${CMAKE_SOURCE_DIR}/tools/check_includes.py
            --root ${CMAKE_SOURCE_DIR}
    )
    # 린터 자체 검사: 일부러 틀린 픽스처에서 정해진 수의 위반을 찾아야 한다
    add_test(
            NAME arch_include_lint_selftest
            COMMAND ${Python3_EXECUTABLE}
            -X utf8
            ${CMAKE_SOURCE_DIR}/tools/check_includes.py
            --root ${CMAKE_SOURCE_DIR}/tests/arch/fixtures
            --expect 31
    )
    set_tests_properties(arch_include_lint arch_include_lint_selftest PROPERTIES LABELS "arch")
    # 문서 · 로드맵 일관성 (링크 · ADR · 태스크 ID · 목표 버전 · 상태 — docs/roadmap/README.md 5장, ADR-0096)
    add_test(NAME docs_consistency
        COMMAND ${Python3_EXECUTABLE} -X utf8 ${CMAKE_SOURCE_DIR}/tools/check_docs.py --root ${CMAKE_SOURCE_DIR})
    # 검사기 자체 시험 — 일부러 틀린 작은 저장소에서 정확히 9 건 (tests/docs/fixtures/README.md)
    add_test(NAME docs_consistency_selftest
        COMMAND ${Python3_EXECUTABLE} -X utf8 ${CMAKE_SOURCE_DIR}/tools/check_docs.py
            --root ${CMAKE_SOURCE_DIR}/tests/docs/fixtures --expect 9)
    # 로드맵 보기 문서 (MASTER_ROADMAP · versions/ · CURRENT_STATUS 의 생성 구간) 가 태스크 등록부와 같은가 —
    # 다르면 python tools/gen_roadmap.py --root . 로 다시 만든다 (docs/development/DOCUMENTATION_GUIDE.md 4장)
    add_test(NAME docs_roadmap_generated
        COMMAND ${Python3_EXECUTABLE} -X utf8 ${CMAKE_SOURCE_DIR}/tools/gen_roadmap.py --root ${CMAKE_SOURCE_DIR} --check)
    set_tests_properties(docs_consistency docs_consistency_selftest docs_roadmap_generated PROPERTIES LABELS "arch")
    # Studio 디자인 토큰 (UI-R2-03, ADR-0176) — 커밋한 theme/DesignTokens.cpp 가 정본 theme/design_tokens.json 과 같은가 (ADR-0249 에 옮김)
    add_test(NAME studio_tokens_sync
        COMMAND ${Python3_EXECUTABLE} -X utf8 ${CMAKE_SOURCE_DIR}/tools/gen_studio_tokens.py --root ${CMAKE_SOURCE_DIR} --check)
    set_tests_properties(studio_tokens_sync PROPERTIES LABELS "arch")
    # 셰이더 코드 생성기 자체 검사 (손으로 만든 SPIR-V 로 리플렉션·병합 규칙) — dxc 없이 모든 OS 에서 (ADR-0019)
    add_test(NAME shader_gen_selftest
        COMMAND ${Python3_EXECUTABLE} -X utf8 ${CMAKE_SOURCE_DIR}/tools/shader/sbx_shader_gen.py --self-test)
    set_tests_properties(shader_gen_selftest PROPERTIES LABELS "unit" PASS_REGULAR_EXPRESSION "self-test OK")
else()
    message(WARNING "Python3 를 찾지 못해 include 경계 테스트(arch_include_lint)를 등록하지 않습니다. CI 에서는 검사됩니다.")
endif()

# 링크 경계 검사 자체 검사: 금지 링크를 일부러 넣은 구성이 실패해야 한다.
# 별도 빌드 폴더에서 구성만 한다 (컴파일하지 않는다).
if(SBX_BUILD_SERVER)
    set(_selftest_args
        -S "${PROJECT_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}/boundary-selftest"
        -G "${CMAKE_GENERATOR}"
        -D CMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        -D SBX_BUILD_TESTS=OFF
        -D SBX_BOUNDARY_SELFTEST=ON)
    # IDE(CLion 등)는 Ninja 를 PATH 가 아니라 CMAKE_MAKE_PROGRAM 으로 넘긴다. 중첩 구성에도 그대로 전달해야
    # "unable to find a build program corresponding to Ninja" 로 실패하지 않는다 (Windows 에서 실제로 발생).
    if(CMAKE_MAKE_PROGRAM)
        list(APPEND _selftest_args -D "CMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}")
    endif()
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND _selftest_args -D "CMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    # Graphics SDK (ADR-0169): 바깥 구성과 같은 공급 — 기본은 external/graphics-sdk (할 일 없음), 설치본이면 그 경로를 넘긴다
    if(SBX_SYSTEM_GRAPHICS_SDK)
        list(APPEND _selftest_args -D SBX_SYSTEM_GRAPHICS_SDK=ON -D "GraphicsSDK_DIR=${GraphicsSDK_DIR}")
    endif()
    add_test(NAME arch_link_boundary_selftest COMMAND "${CMAKE_COMMAND}" ${_selftest_args})
    # 종료 코드가 아니라 메시지로 판정한다 — 다른 이유(컴파일러 탐지 실패 등)로 실패해도 통과하면 안 되므로.
    # 중첩 구성이 컴파일러 자체를 못 쓰면(환경 문제) 실패가 아니라 SKIP 으로 보고한다.
    set_tests_properties(arch_link_boundary_selftest PROPERTIES LABELS "arch"
        PASS_REGULAR_EXPRESSION "SBX boundary violation: GenesyraServer must not link GenesyraPlatform"
        SKIP_REGULAR_EXPRESSION "is not able to compile a simple test program")
    # MSVC: IDE(CLion 등)는 vcvars 환경(LIB·INCLUDE·LIBPATH)을 구성·빌드에만 주고 CTest 에는 주지 않는다 →
    # 중첩 구성의 링크가 "kernel32.lib 를 열 수 없다"(LNK1104)로 실패한다 (Windows 에서 실제로 발생).
    # 구성 시점의 값을 테스트 환경으로 넘긴다. 값 안의 '\\'·';' 는 이스케이프한다.
    if(MSVC)
        set(_selftest_env)
        foreach(_var IN ITEMS LIB INCLUDE LIBPATH)
            if(DEFINED ENV{${_var}})
                string(REPLACE "\\" "\\\\" _value "$ENV{${_var}}")   # '\' 는 CTest 가 이스케이프로 읽는다
                string(REPLACE ";" "\;" _value "${_value}")
                list(APPEND _selftest_env "${_var}=set:${_value}")
            endif()
        endforeach()
        if(_selftest_env)
            set_tests_properties(arch_link_boundary_selftest PROPERTIES ENVIRONMENT_MODIFICATION "${_selftest_env}")
        endif()
    endif()
endif()

# 서버 · 도구 전용 구성 (APP-C-03, ADR-0244): Client · IDE · 시험 · 벤치를 끈 구성이 GUI 스택 (창 · 렌더 · GraphicsSDK · GraphicsUI · ImGui ·
# 편집기 / IDE 화면) 없이 구성된다 — 루트 CMakeLists 끝의 검사가 그 타깃이 생기면 구성을 멈춘다. 구성만 한다 (전체 빌드 · 서버 실행은
# CI 의 server-only 잡 — 이 시험은 그 경계가 깨지면 로컬에서 바로 알린다). 위 시험과 같은 컴파일러 · 생성기 · 환경 전달.
if(SBX_BUILD_SERVER)
    set(_headless_args
        -S "${PROJECT_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}/headless-configure"
        -G "${CMAKE_GENERATOR}"
        -D CMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        -D SBX_BUILD_CLIENT=OFF -D SBX_BUILD_IDE=OFF -D SBX_BUILD_HUB=OFF -D SBX_BUILD_TESTS=OFF
        -D SBX_BUILD_BENCH=OFF)
    if(CMAKE_MAKE_PROGRAM)
        list(APPEND _headless_args -D "CMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}")
    endif()
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND _headless_args -D "CMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    add_test(NAME arch_headless_configure COMMAND "${CMAKE_COMMAND}" ${_headless_args})
    set_tests_properties(arch_headless_configure PROPERTIES LABELS "arch"
        PASS_REGULAR_EXPRESSION "SBX headless build: no GUI targets"
        FAIL_REGULAR_EXPRESSION "SBX headless build violation|CMake Error"
        SKIP_REGULAR_EXPRESSION "is not able to compile a simple test program")
    if(MSVC AND _selftest_env)
        set_tests_properties(arch_headless_configure PROPERTIES ENVIRONMENT_MODIFICATION "${_selftest_env}")
    endif()
endif()

# 게임만 구성 (APP-G-01, ADR-0266): Studio · IDE · Hub · 시험 · 벤치를 끈 구성이 Client · Server · 도구만 — 편집기 · 공용 컨트롤 · Studio · IDE ·
# Hub 화면 타깃 없이 구성된다 (루트 CMakeLists 끝의 검사). 구성만 (빌드 · 실행 확인은 DEVELOPMENT_LOG · BUILD_AND_PACKAGING 의 명령).
if(SBX_BUILD_SERVER AND SBX_BUILD_CLIENT)
    set(_game_only_args
        -S "${PROJECT_SOURCE_DIR}"
        -B "${CMAKE_BINARY_DIR}/game-only-configure"
        -G "${CMAKE_GENERATOR}"
        -D CMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        -D SBX_BUILD_STUDIO=OFF -D SBX_BUILD_IDE=OFF -D SBX_BUILD_HUB=OFF -D SBX_BUILD_TESTS=OFF -D SBX_BUILD_BENCH=OFF)
    if(CMAKE_MAKE_PROGRAM)
        list(APPEND _game_only_args -D "CMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}")
    endif()
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND _game_only_args -D "CMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    if(SBX_SYSTEM_GRAPHICS_SDK) # Client 는 GUI 스택을 쓴다 — 바깥 구성과 같은 Graphics SDK 공급 (ADR-0169)
        list(APPEND _game_only_args -D SBX_SYSTEM_GRAPHICS_SDK=ON -D "GraphicsSDK_DIR=${GraphicsSDK_DIR}")
    endif()
    add_test(NAME arch_game_only_configure COMMAND "${CMAKE_COMMAND}" ${_game_only_args})
    set_tests_properties(arch_game_only_configure PROPERTIES LABELS "arch"
        PASS_REGULAR_EXPRESSION "SBX game-only build: no authoring targets"
        FAIL_REGULAR_EXPRESSION "SBX game-only build violation|CMake Error"
        SKIP_REGULAR_EXPRESSION "is not able to compile a simple test program")
    if(MSVC AND _selftest_env)
        set_tests_properties(arch_game_only_configure PROPERTIES ENVIRONMENT_MODIFICATION "${_selftest_env}")
    endif()
    # 시험을 켠 채 Studio 를 끄면 구성이 멈춘다 (시험이 GenesyraStudio 를 쓴다)
    set(_studio_off_args ${_game_only_args})
    list(TRANSFORM _studio_off_args REPLACE "game-only-configure$" "studio-off-tests-configure")
    list(TRANSFORM _studio_off_args REPLACE "^SBX_BUILD_TESTS=OFF$" "SBX_BUILD_TESTS=ON")
    add_test(NAME arch_studio_off_needs_tests_off COMMAND "${CMAKE_COMMAND}" ${_studio_off_args})
    set_tests_properties(arch_studio_off_needs_tests_off PROPERTIES LABELS "arch"
        PASS_REGULAR_EXPRESSION "SBX_BUILD_STUDIO=OFF 는 SBX_BUILD_TESTS=OFF 와 함께"
        SKIP_REGULAR_EXPRESSION "is not able to compile a simple test program")
    if(MSVC AND _selftest_env)
        set_tests_properties(arch_studio_off_needs_tests_off PROPERTIES ENVIRONMENT_MODIFICATION "${_selftest_env}")
    endif()
endif()
