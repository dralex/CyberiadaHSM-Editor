cmake_minimum_required(VERSION 3.10)

# macOS: the oldest release the .app runs on (Qt 5.15 needs 10.13), else the
# compiler targets the build Mac's own; set before project(), unused elsewhere
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.14" CACHE STRING "The oldest macOS to run on")

project(CyberiadaPro VERSION 1.0.0 LANGUAGES C CXX)

# optimised with the symbols unless another type is asked for; a generator of
# several configurations has its type given at the build
get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT _multi_config AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "The build type" FORCE)
endif()

# the release names: the package, install folder and translation domain, and
# the vendor and application names that place the settings and the user data
set(CYBERIADA_PACKAGE "cyberiada-pro")
set(CYBERIADA_VENDOR "Cyberiada")
set(CYBERIADA_APP_NAME "CyberiadaPro")
# the pre-release name whose settings are adopted once (EDIT-UI-5)
set(CYBERIADA_LEGACY_APP_NAME "Cyberiada State Machine Editor")

# the system CMake package configs live here on Debian/Ubuntu; on other
# platforms the Cyberiada dependencies are found through CMAKE_PREFIX_PATH
if(UNIX)
  list(APPEND CMAKE_MODULE_PATH /usr/lib/cmake)
endif()

# capture the git revision at configure time for the session-log header
find_package(Git QUIET)
set(CYBERIADA_GIT_REVISION "unknown")
if(Git_FOUND)
  # a build container may run as another user than the checkout's owner (the
  # Windows cross-build runs as root): git refuses such a tree unless told it is
  # safe - a newer git from the command line, an older one (Ubuntu 22.04's) only
  # from the global config, which windows-docker/cross-build.sh sets - and the
  # status must not rewrite its index
  set(_git ${GIT_EXECUTABLE} -c safe.directory=${CMAKE_CURRENT_SOURCE_DIR}
      --no-optional-locks -C ${CMAKE_CURRENT_SOURCE_DIR})
  execute_process(COMMAND ${_git} rev-parse --short HEAD
    OUTPUT_VARIABLE _rev OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _rc)
  if(_rc EQUAL 0)
    set(CYBERIADA_GIT_REVISION "${_rev}")
    execute_process(COMMAND ${_git} status --porcelain -uno
      OUTPUT_VARIABLE _dirty OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_dirty)
      set(CYBERIADA_GIT_REVISION "${_rev}-dirty")
    endif()
  endif()
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/version.h @ONLY)

# the dependencies are found in the system prefix or in CMAKE_PREFIX_PATH
find_package(cyberiadamlpp REQUIRED)
find_package(cyberiadaml REQUIRED)

find_package(QtPropertyBrowser REQUIRED)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# the sources are UTF-8: MSVC reads a file without a BOM in the code page of the
# system, which garbles QStringLiteral("…") and the u8 literals of the tests
if(MSVC)
  add_compile_options(/utf-8)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(CMAKE_VERSION VERSION_LESS "3.7.0")
    set(CMAKE_INCLUDE_CURRENT_DIR ON)
endif()

find_package(Qt5 COMPONENTS Widgets Network REQUIRED)
# the Svg module may live outside the Qt5 tree, so it is looked up on its own;
# the Qt5 components above must be found first, the Svg config depends on them
find_package(Qt5Svg REQUIRED)

# the Markdown rendering (docs/MARKDOWN.md): md4c reads it (EDIT-MODE-17), JKQTMathText
# draws the formulas
option(CYBERIADA_WITH_MATH "draw the TeX formulas with JKQTMathText and the plots with JKQtPlotter" ON)
message(STATUS "TeX formulas and plots: ${CYBERIADA_WITH_MATH}")
add_subdirectory(3rdparty)

# the interface translations (docs/TRANSLATION.md): English is the source
# language, each code below has translations/<domain>_<code>.ts
find_package(Qt5LinguistTools REQUIRED)
set(EDITOR_TRANSLATIONS ru)
set(EDITOR_TS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/translations)
set(EDITOR_I18N_DIR ${CMAKE_CURRENT_BINARY_DIR}/i18n)
set(EDITOR_TS_FILES)
set(PROPERTYBROWSER_TS_FILES)
foreach(_lang ${EDITOR_TRANSLATIONS})
  list(APPEND EDITOR_TS_FILES ${EDITOR_TS_DIR}/${CYBERIADA_PACKAGE}_${_lang}.ts)
  list(APPEND PROPERTYBROWSER_TS_FILES ${EDITOR_TS_DIR}/qtpropertybrowser_${_lang}.ts)
endforeach()
set_source_files_properties(${EDITOR_TS_FILES} ${PROPERTYBROWSER_TS_FILES}
  PROPERTIES OUTPUT_LOCATION ${EDITOR_I18N_DIR})
qt5_add_translation(EDITOR_QM_FILES ${EDITOR_TS_FILES} ${PROPERTYBROWSER_TS_FILES})

# Qt's own strings (the standard buttons and dialogs) travel in the resources:
# the Windows and macOS bundles carry no Qt translations
set(QT_TRANSLATIONS_DIR "" CACHE PATH "the translations of Qt (default: asked from qmake)")
set(_qt_tr_dir ${QT_TRANSLATIONS_DIR})
if(NOT _qt_tr_dir)
  get_target_property(_qmake Qt5::qmake IMPORTED_LOCATION)
  execute_process(COMMAND ${_qmake} -query QT_INSTALL_TRANSLATIONS
    OUTPUT_VARIABLE _qt_tr_dir OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
foreach(_lang ${EDITOR_TRANSLATIONS})
  if(EXISTS "${_qt_tr_dir}/qtbase_${_lang}.qm")
    configure_file(${_qt_tr_dir}/qtbase_${_lang}.qm ${EDITOR_I18N_DIR}/qtbase_${_lang}.qm COPYONLY)
    list(APPEND EDITOR_QM_FILES ${EDITOR_I18N_DIR}/qtbase_${_lang}.qm)
  else()
    message(STATUS "qtbase_${_lang}.qm is not in '${_qt_tr_dir}': the Qt dialogs stay English")
  endif()
endforeach()

# the compiled translations become the :/i18n resources of the core library
set(_qrc "<RCC>\n  <qresource prefix=\"/i18n\">\n")
foreach(_qm ${EDITOR_QM_FILES})
  get_filename_component(_name ${_qm} NAME)
  string(APPEND _qrc "    <file alias=\"${_name}\">i18n/${_name}</file>\n")
endforeach()
string(APPEND _qrc "  </qresource>\n</RCC>\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/i18n.qrc.new "${_qrc}")
configure_file(${CMAKE_CURRENT_BINARY_DIR}/i18n.qrc.new ${CMAKE_CURRENT_BINARY_DIR}/i18n.qrc COPYONLY)
qt5_add_resources(EDITOR_I18N_SOURCES ${CMAKE_CURRENT_BINARY_DIR}/i18n.qrc)

# refresh the .ts files from the sources (run by hand, never by the build);
# the property browser labels need its checkout: -DQTPROPERTYBROWSER_SOURCE_DIR=...
set(QTPROPERTYBROWSER_SOURCE_DIR "" CACHE PATH "the QtPropertyBrowser checkout for translations-update")
file(GLOB _tr_sources
  ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h ${CMAKE_CURRENT_SOURCE_DIR}/*.ui
  ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/*.h
  ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/*.ui)
string(REPLACE ";" "\n" _tr_list "${_tr_sources}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/translations-sources.lst "${_tr_list}\n")
set(_tr_commands COMMAND Qt5::lupdate -locations relative
  @${CMAKE_CURRENT_BINARY_DIR}/translations-sources.lst -ts ${EDITOR_TS_FILES})
if(QTPROPERTYBROWSER_SOURCE_DIR)
  list(APPEND _tr_commands COMMAND Qt5::lupdate -locations relative
    ${QTPROPERTYBROWSER_SOURCE_DIR}/src -ts ${PROPERTYBROWSER_TS_FILES})
endif()
add_custom_target(translations-update ${_tr_commands} VERBATIM
  COMMENT "Updating the translation sources")

# the core library: everything but the entry point, linkable from the
# in-process tests (see docs/TESTING.md, L4)
add_library(CyberiadaEditorCore STATIC
  smeditor_window.ui
  # the resources live in the core so the in-process tests get the bundled
  # font and the icons too; FontManager pulls them in with Q_INIT_RESOURCE
  smeditor.qrc
  # the compiled translations (:/i18n), initialised by interface_language.cpp
  ${EDITOR_I18N_SOURCES}
  myassert.cpp
  cyberiadasm_model.cpp
    cyberiadasm_undo.cpp
  cyberiadasm_view.cpp
  smeditor_window.cpp
  smeditor_window_arch.cpp
  smeditor_window_project.cpp
  smeditor_window_check.cpp
  smeditor_window_implicit.cpp
  smeditor_window_interface.cpp smeditor_window_sync.cpp smeditor_window_data.cpp smeditor_window_record.cpp
  smeditor_window_calibration.cpp
  smeditor_window_assistant.cpp
  document_mode.h document_mode.cpp
  editor_document.h editor_document.cpp
  text_document.h text_document.cpp
  markdown_view.h markdown_view.cpp
  markdown_pdf.h markdown_pdf.cpp
  markdown_importer.h markdown_importer.cpp
  markdown_md4c_reader.cpp
  markdown_objects.h markdown_objects.cpp
  markdown_tools.h markdown_tools.cpp
  markdown_formula.h markdown_formula.cpp
  markdown_outline.h markdown_outline.cpp
  markdown_outline_model.h markdown_outline_model.cpp
  markdown_outline_view.h markdown_outline_view.cpp
  svg_source.h svg_source.cpp
  math_renderer.h math_renderer.cpp
  svg_markers.h svg_markers.cpp
  code_editor.h code_editor.cpp
  json_text.h json_text.cpp
  si_units.h si_units.cpp
  tex_symbol.h tex_symbol.cpp
  tex_expression.h tex_expression.cpp
  data_model.h data_model.cpp
  json_edit.h json_edit.cpp
  data_edit.h data_edit.cpp
  data_description.h data_description.cpp
  data_context.h data_context.cpp
  quantity_symbols.h quantity_symbols.cpp
  ontology_symbols.h ontology_symbols.cpp
  calibration.h calibration.cpp
  data_tree_model.h data_tree_model.cpp
  data_table_model.h data_table_model.cpp
  data_stores_model.h data_stores_model.cpp
  data_view.h data_view.cpp
  data_document.h data_document.cpp
  data_properties_view.h data_properties_view.cpp
  program_code.h program_code.cpp
  program_names.h program_names.cpp
  program_events.h program_events.cpp
  program_edit.h program_edit.cpp
  program_interface.h program_interface.cpp
  interface_view.h interface_view.cpp
  element_library.h element_library.cpp
  platform_catalog.h platform_catalog.cpp
  execution_context.h execution_context.cpp
  project_root.h project_root.cpp
  project_model.h project_model.cpp
  project_service.h project_service.cpp
  project_maker.h project_maker.cpp
  project_view.h project_view.cpp
  arch_reference.h arch_reference.cpp
  board_parts.h board_parts.cpp
  project_files.h project_files.cpp
  diagram_guard.h diagram_guard.cpp
  sync_engine.h sync_engine.cpp
  scheme_sync.h scheme_sync.cpp
  record.h record.cpp
  record_store.h record_store.cpp
  recorder.h recorder.cpp
  record_rows_model.h record_rows_model.cpp
  record_document.h record_document.cpp
  record_properties_view.h record_properties_view.cpp
  record_request.h
  record_series.h record_series.cpp
  record_list.h record_list.cpp
  record_plot.h record_plot.cpp
  records_document.h records_document.cpp
  dialogs/record_dialog.h dialogs/record_dialog.cpp
  project_checks.h project_checks.cpp project_checks_data.cpp
  implicit_architecture.h implicit_architecture.cpp
  implicit_bar.h implicit_bar.cpp
  arch_layout.h arch_layout.cpp
  arch_router.h arch_router.cpp
  timing_log.h timing_log.cpp
  arch_edit.h arch_edit.cpp
  system_terminal.h system_terminal.cpp
  find_query.h find_query.cpp
  find_bar.h find_bar.cpp
  disk_state.h disk_state.cpp
  notice_bar.h notice_bar.cpp
  disk_bar.h disk_bar.cpp
  git_process.h git_process.cpp
  repository_status.h repository_status.cpp
  repository_service.h repository_service.cpp
  repository_icons.h repository_icons.cpp
  repository_model.h repository_model.cpp
  elided_label.h
  repository_view.h repository_view.cpp
  history_view.h history_view.cpp
  shortcut_map.h shortcut_map.cpp
  autoreplace.h autoreplace.cpp
  markdown_lines.h markdown_lines.cpp
  text_fill.h text_fill.cpp
  text_indent.h text_indent.cpp
  indenter.h indenter.cpp
  diagram_find.h diagram_find.cpp
  comparison_document.h comparison_document.cpp
  diff_document.h diff_document.cpp
  text_diff.h text_diff.cpp
  text_diff_view.h text_diff_view.cpp
  text_diff_document.h text_diff_document.cpp
  cyberiadasm_editor_document.cpp
  cyberiadasm_properties_widget.cpp
  cyberiadasm_editor_view.cpp
  cyberiadasm_editor_scene.cpp
  cyberiadasm_editor_scene_arch.cpp
  cyberiadasm_editor_items.cpp
  batch_driver.h batch_driver.cpp
  batch_script.h batch_script.cpp
  batch_git.h batch_git.cpp
  batch_assistant.h batch_assistant.cpp
  batch_mcp.h batch_mcp.cpp
  batch_project.h batch_project.cpp batch_data.h batch_data.cpp
  cyberiadasm_dump.h cyberiadasm_dump.cpp
  cyberiadasm_render.h cyberiadasm_render.cpp
  dotsignal.h dotsignal.cpp
  editable_text_item.h editable_text_item.cpp
  cyberiadasm_editor_vertex_item.h cyberiadasm_editor_vertex_item.cpp
  cyberiadasm_editor_state_item.h cyberiadasm_editor_state_item.cpp
  cyberiadasm_editor_transition_item.h cyberiadasm_editor_transition_item.cpp
  edge_geometry.h edge_geometry.cpp
  subject_fragment.h subject_fragment.cpp
  cyberiadasm_editor_subject_item.h cyberiadasm_editor_subject_item.cpp
  cyberiadasm_editor_sm_item.h cyberiadasm_editor_sm_item.cpp
  cyberiadasm_editor_choice_item.h cyberiadasm_editor_choice_item.cpp
  cyberiadasm_editor_comment_item.h cyberiadasm_editor_comment_item.cpp
  cyberiadasm_editor_arch_items.h cyberiadasm_editor_arch_items.cpp
  fontmanager.h fontmanager.cpp
  code_highlighter.h code_highlighter.cpp
  text_scheme.h text_scheme.cpp
  meta_choice_menu.h meta_choice_menu.cpp
  dialogs/stateactiondialog.h dialogs/stateactiondialog.cpp
  dialogs/assistant_answer_dialog.h dialogs/assistant_answer_dialog.cpp
  dialogs/multilinetextdialog.h dialogs/multilinetextdialog.cpp
  dialogs/fragmentdialog.h dialogs/fragmentdialog.cpp
  dialogs/about_dialog.h dialogs/about_dialog.cpp
  dialogs/export_image_dialog.h dialogs/export_image_dialog.cpp
  dialogs/insert_image_dialog.h dialogs/insert_image_dialog.cpp
  dialogs/insert_diagram_dialog.h dialogs/insert_diagram_dialog.cpp
  dialogs/insert_link_dialog.h dialogs/insert_link_dialog.cpp
  dialogs/insert_formula_dialog.h dialogs/insert_formula_dialog.cpp
  dialogs/commit_dialog.h dialogs/commit_dialog.cpp
  dialogs/revision_dialog.h dialogs/revision_dialog.cpp
  dialogs/branch_dialog.h dialogs/branch_dialog.cpp
  dialogs/merge_dialog.h dialogs/merge_dialog.cpp
  dialogs/new_project_dialog.h dialogs/new_project_dialog.cpp
  dialogs/create_architecture_dialog.h dialogs/create_architecture_dialog.cpp
  dialogs/sync_dialog.h dialogs/sync_dialog.cpp
  dialogs/ticked_rows_dialog.h dialogs/ticked_rows_dialog.cpp
  dialogs/schemes_dialog.h dialogs/schemes_dialog.cpp
  dialogs/new_port_dialog.h dialogs/new_port_dialog.cpp
  dialogs/alias_dialog.h dialogs/alias_dialog.cpp
  dialogs/data_update_dialog.h dialogs/data_update_dialog.cpp
  dialogs/calibration_dialog.h dialogs/calibration_dialog.cpp
  dialogs/file_dialog.h dialogs/file_dialog.cpp
  dialogs/open_file_dialog.h dialogs/open_file_dialog.cpp dialogs/open_file_dialog.ui
  dialogs/save_file_dialog.h dialogs/save_file_dialog.cpp dialogs/save_file_dialog.ui
  dialogs/preferences_dialog.h dialogs/preferences_dialog.cpp dialogs/preferences_dialog.ui
  dialogs/shortcuts_page.h dialogs/shortcuts_page.cpp
  dialogs/autoreplace_page.h dialogs/autoreplace_page.cpp
  dialogs/models_page.h dialogs/models_page.cpp
  dialogs/usage_view.h dialogs/usage_view.cpp
  dialogs/plugin_context_box.h dialogs/plugin_context_box.cpp
  dialogs/assistant_history_dialog.h dialogs/assistant_history_dialog.cpp
  dialogs/text_scheme_panel.h dialogs/text_scheme_panel.cpp
  settings_manager.h settings_manager.cpp
  interface_language.h interface_language.cpp
  gesture_log.h gesture_log.cpp
  llm_profiles.h llm_profiles.cpp
  llm_client.h llm_client.cpp
  llm_usage.h llm_usage.cpp
  assistant_context.h assistant_context.cpp
  assistant_dialog.h assistant_dialog.cpp
  assistant_loop.h assistant_loop.cpp
  document_operations.h document_operations.cpp
  assistant_tools.h assistant_tools.cpp
  plugin_context.h plugin_context.cpp
  mcp_server.h mcp_server.cpp
  assistant_view.h assistant_view.cpp
  plugin_descriptor.h plugin_descriptor.cpp
  plugin_conditions.h plugin_conditions.cpp
  plugin_values.h plugin_values.cpp
  plugin_registry.h plugin_registry.cpp
  plugin_runner.h plugin_runner.cpp
  plugin_channel.h plugin_channel.cpp
  plugin_session.h plugin_session.cpp
  batch_session.h batch_session.cpp
  batch_plugin.h batch_plugin.cpp
  plugins_menu.h plugins_menu.cpp
  dialogs/plugin_parameter_dialog.h dialogs/plugin_parameter_dialog.cpp
  dialogs/plugin_manager_dialog.h dialogs/plugin_manager_dialog.cpp
  plugin_dock.h plugin_dock.cpp
  plugin_session_view.h plugin_session_view.cpp
)

# the forms are compiled into the core, so its generated headers must be reachable
# by everything that links it; a multi-config generator (Visual Studio) writes them
# into include_<config>
get_property(CORE_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(CORE_MULTI_CONFIG)
  set(CORE_FORMS_INCLUDE ${CMAKE_CURRENT_BINARY_DIR}/CyberiadaEditorCore_autogen/include_$<CONFIG>)
else()
  set(CORE_FORMS_INCLUDE ${CMAKE_CURRENT_BINARY_DIR}/CyberiadaEditorCore_autogen/include)
endif()
target_include_directories(CyberiadaEditorCore PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  # the generated version.h lives in the build dir
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CORE_FORMS_INCLUDE}
  ${QTPROPERTYBROWSER_INCLUDE_DIR}
  ${cyberiadaml_INCLUDE_DIRS}
  ${cyberiadamlpp_INCLUDE_DIRS}
  )
target_link_libraries(CyberiadaEditorCore PUBLIC
  Qt5::Network
  Qt5::Widgets
  Qt5::Svg
  ${QTPROPERTYBROWSER_LIBRARY}
  ${cyberiadaml_LIBRARIES}
  ${cyberiadamlpp_LIBRARIES}
  md4c
  )
if(CYBERIADA_WITH_MATH)
  target_link_libraries(CyberiadaEditorCore PUBLIC CyberiadaMathText CyberiadaPlot)
  target_compile_definitions(CyberiadaEditorCore PUBLIC CYBERIADA_WITH_MATH)
endif()

add_executable(CyberiadaPro
  main.cpp
)
target_link_libraries(CyberiadaPro CyberiadaEditorCore)

if(WIN32)
  # build as a GUI-subsystem app so no console window opens behind the editor;
  # MinGW passes -mwindows while main() still runs via mainCRTStartup, and batch
  # mode still returns its exit code (the tests launch it with start /wait)
  set_target_properties(CyberiadaPro PROPERTIES WIN32_EXECUTABLE ON)
  if(TARGET Qt5::WinMain)
    target_link_libraries(CyberiadaPro Qt5::WinMain)
  endif()
  # the icon of the executable in every size (Explorer, the taskbar, the shortcuts)
  enable_language(RC)
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/cyberiada-pro.rc
       "IDI_ICON1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/images/cyberiada.ico\"\n")
  target_sources(CyberiadaPro PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/cyberiada-pro.rc)
endif()

if(APPLE)
  # build a .app bundle so macdeployqt can turn it into a self-contained .dmg
  set_target_properties(CyberiadaPro PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in
    MACOSX_BUNDLE_BUNDLE_NAME "CyberiadaPro"
    MACOSX_BUNDLE_GUI_IDENTIFIER "dev.cyberiada.pro"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_ICON_FILE "cyberiada.icns")
  # include the icon in Contents/Resources when it has been generated
  # (packaging/macos/make-icns.sh, run by build-macos.sh before configuring)
  set(_cyb_icns ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/cyberiada.icns)
  if(EXISTS ${_cyb_icns})
    set_source_files_properties(${_cyb_icns} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(CyberiadaPro PRIVATE ${_cyb_icns})
  endif()
endif()

# installation and Debian packaging (mirrors the Cyberiada libraries)
include(GNUInstallDirs)
install(TARGETS CyberiadaPro
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT runtime
  BUNDLE DESTINATION . COMPONENT runtime)   # the .app of macOS
if(UNIX AND NOT APPLE)
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/${CYBERIADA_PACKAGE}.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT runtime)
  # the MIME type of the desktop entry (shared-mime-info's trigger registers it)
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/${CYBERIADA_PACKAGE}-mime.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages
    RENAME ${CYBERIADA_PACKAGE}.xml COMPONENT runtime)
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/images/cyberiada.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps
    RENAME ${CYBERIADA_PACKAGE}.png COMPONENT runtime)
  # the sizes of the icon theme, which the dock and the menus take: the small ones drawn
  # with widened lines (images/make-icons.py), not the 256 px picture shrunk
  foreach(_size 16 24 32 48 64 96 128)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/images/cyberiada-${_size}.png
      DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${_size}x${_size}/apps
      RENAME ${CYBERIADA_PACKAGE}.png COMPONENT runtime)
  endforeach()
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/images/cyberiada.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME ${CYBERIADA_PACKAGE}.png COMPONENT runtime)
  # the element library, the system folder of the editor (docs/ELEMENTS.md)
  install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/elements/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/cyberiada-pro/elements COMPONENT runtime)
  # user-facing docs travel with the package (the editor has no ChangeLog yet)
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/README.md
                ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/${CYBERIADA_PACKAGE} COMPONENT runtime)

  # the machine-readable (DEP-5) copyright, where the Debian policy wants it
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/debian-copyright
      DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/${CYBERIADA_PACKAGE} RENAME copyright COMPONENT runtime)
  # QtPropertyBrowser has no distribution package: bundle it privately and point
  # the installed binary at it through an rpath, so the .deb needs no extra package
  install(FILES ${QTPROPERTYBROWSER_LIBRARY}
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/${CYBERIADA_PACKAGE} COMPONENT runtime)
  set_target_properties(CyberiadaPro PROPERTIES
    INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}/${CYBERIADA_PACKAGE}")
endif()

set(CPACK_PACKAGE_NAME "${CYBERIADA_PACKAGE}")
# optional per-release suffix (e.g. ubuntu2404) for the package version, so the
# distro-dependent editor .deb is distinguishable across Ubuntu releases
set(DISTRO_TAG "" CACHE STRING "distribution suffix appended to the package version")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/CyberiadaProPackOptions.cmake.in"
               "${CMAKE_CURRENT_BINARY_DIR}/CyberiadaProPackOptions.cmake" @ONLY)
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/CyberiadaProPackOptions.cmake")
include(CPack)

enable_testing()
add_subdirectory(tests)
