# The L0 smoke test suite: open every diagram in batch mode offscreen and
# check the exit code (see docs/TESTING.md)

find_package(Qt5 COMPONENTS Test REQUIRED)

# bake the Qt runtime location into the test environment: the Qt in use may
# live outside the system paths, and RUNPATH does not cover transitive
# dependencies or the dlopen'ed platform plugin
get_target_property(_qt5_core_lib Qt5::Core LOCATION)
get_filename_component(QT5_LIB_DIR "${_qt5_core_lib}" DIRECTORY)
get_filename_component(_qtpb_lib_dir "${QTPROPERTYBROWSER_LIBRARY}" DIRECTORY)

set(L0_LIBRARY_PATH "${QT5_LIB_DIR}:${_qtpb_lib_dir}")
if(DEFINED ENV{LD_LIBRARY_PATH})
  set(L0_LIBRARY_PATH "${L0_LIBRARY_PATH}:$ENV{LD_LIBRARY_PATH}")
endif()

# the good text dumps depend on the glyph metrics, and the fontconfig
# substitution differs between machines: expose the bundled fonts only
set(TEST_FONT_DIR ${PROJECT_SOURCE_DIR}/fonts)
set(TEST_FONT_CACHE ${CMAKE_CURRENT_BINARY_DIR}/fontcache)
configure_file(fonts.conf.in fonts.conf @ONLY)

set(L0_ENVIRONMENT
  "QT_QPA_PLATFORM=offscreen"
  "FONTCONFIG_FILE=${CMAKE_CURRENT_BINARY_DIR}/fonts.conf"
  "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/config"
  # no plugin of the machine reaches a case (EDIT-PLUG-1)
  "XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/data"
  # the same on every system: the preferences in an ini file, the user plugins in
  # the build dir (Windows keeps them in the registry and %APPDATA% otherwise)
  "CYBERIADA_PRO_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/config"
  "CYBERIADA_PRO_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/data"
  "CYBERIADA_PRO_PLUGIN_PATH="
  "LD_LIBRARY_PATH=${L0_LIBRARY_PATH}")
if(EXISTS "${QT5_LIB_DIR}/qt5/plugins")
  list(APPEND L0_ENVIRONMENT "QT_PLUGIN_PATH=${QT5_LIB_DIR}/qt5/plugins")
endif()
if(WIN32)
  # the offscreen platform of Windows reads its fonts from a folder, not fontconfig:
  # the bundled ones, as fonts.conf gives them on Linux
  list(APPEND L0_ENVIRONMENT "QT_QPA_FONTDIR=${TEST_FONT_DIR}")
endif()

# ctest re-reads this file on every run: the log then names the commit it tested
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PrintRevision.cmake)

# A case that compares a rendered image, or a text dump carrying font-metric
# geometry, cannot hold against the goldens on a host with another font
# rasterizer (macOS CoreText), where the glyph metrics - and so the laid-out
# geometry - differ. Such a case is labelled host:render, so ctest -LE host:render
# runs the font-independent remainder on any platform (see docs/TESTING.md). The
# verdict is read from the good file itself - an image, a dump shown with text, or
# a == scene section with an off-grid coordinate - so it stays right as the
# goldens change; every dump/render family passes its good file (text TRUE when
# the run shows text) through here.
function(_cyb_mark_render test good text)
  set(_render OFF)
  if(text)
    set(_render ON)
  elseif(good MATCHES "\\.(png|svg)$")
    set(_render ON)
  elseif(good AND EXISTS "${good}")
    file(STRINGS "${good}" _lines)
    set(_scene OFF)
    foreach(_l IN LISTS _lines)
      if(_l MATCHES "^== scene")
        set(_scene ON)
      elseif(_l MATCHES "^== ")
        set(_scene OFF)
      elseif(_scene)
        string(REGEX MATCHALL "[0-9]+\\.[0-9][0-9]" _nums "${_l}")
        foreach(_n ${_nums})
          if(NOT _n MATCHES "\\.00$" AND NOT _n MATCHES "\\.50$")
            set(_render ON)
          endif()
        endforeach()
      endif()
    endforeach()
  endif()
  if(_render)
    set_property(TEST ${test} APPEND PROPERTY LABELS "host:render")
  endif()
endfunction()

function(add_l0_test name expected_code)
  add_test(NAME l0-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/diagrams/${name}.graphml
      -DEXPECTED=${expected_code}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l0-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

# valid CyberiadaML-1.0 documents must open cleanly
foreach(diagram
    choice
    comment-transition
    components
    cyb-geometry
    empty-actions
    geometry
    hierarchy
    label-geometry
    lift
    meta
    multiline-actions
    overlap
    polyline
    resize-hold
    sources
    submachine-points
    two-sm-bordered
    two-sms)
  add_l0_test(${diagram} 0)
endforeach()

# broken documents must fail with the load-error code, not hang or crash
foreach(diagram
    broken-xml
    broken-format)
  add_l0_test(${diagram} 2)
endforeach()

# valid diagrams the editor cannot edit are refused, not damaged (EDIT-IO-10)
foreach(diagram
    do-activity
    two-regions)
  add_l0_test(${diagram} 2)
endforeach()

# the default mode reads the point of a comment as a loose rect (the Lapki dialect)
add_l0_test(broken-point-comment 0)

# the strict standard checks reject what the default mode accepts
function(add_l0_strict_test name expected_code)
  add_test(NAME l0-strict-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/diagrams/${name}.graphml
      -DEXPECTED=${expected_code}
      -DSTRICT=1
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l0-strict-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

# the metainformation graph of meta.graphml misses the first dStateMachine key
add_l0_strict_test(hierarchy 0)
add_l0_strict_test(meta 2)
# the final PNST 1044 text: an unnamed entry point (8.3.1), defer on a transition (6.8.1)
add_l0_strict_test(unnamed-point 2)
add_l0_strict_test(defer-on-transition 2)
add_l0_strict_test(broken-point-comment 2)

# the reconstruction mode repairs malformed geometry instead
add_test(NAME l0-point-comment-reconstruct
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/diagrams/broken-point-comment.graphml
    -DEXPECTED=0
    -DRECONSTRUCT=1
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(l0-point-comment-reconstruct PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${L0_ENVIRONMENT}")

# a missing file argument is a usage error
add_test(NAME l0-usage
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DEXPECTED=1
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(l0-usage PROPERTIES TIMEOUT 60 ENVIRONMENT "${L0_ENVIRONMENT}")

# The L1 dump test suite: the canonical document/scene dump of every valid
# diagram must match the reviewed good file (see docs/TESTING.md); the input
# path is relative so the dumped file name stays machine-independent
function(add_l1_test name)
  add_test(NAME l1-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${name}.graphml
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/l1-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l1-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(l1-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-output.txt" FALSE)
endfunction()

foreach(diagram
    choice
    comment-transition
    components
    cyb-geometry
    empty-actions
    geometry
    hierarchy
    label-geometry
    lift
    meta
    multiline-actions
    polyline
    sources
    two-sms)
  add_l1_test(${diagram})
endforeach()

# the Edit > Language / Edit > Markup document choices as batch verbs
# (set-platform-language / set-markup), for the headless text/code tests
function(add_meta_choice_test name diagram)
  add_test(NAME meta-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/meta-${name}.script
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/meta-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/meta-${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(meta-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_meta_choice_test(choices meta)

# The text metrics test suite: the font and the layout of every text item
# must match the reviewed good file. The glyphs are never compared: their
# rasterization follows the freetype build, while the metrics with the pinned
# font, the pinned dpi and the hinting turned off follow the font file only
# (see docs/TESTING.md)
function(add_text_dump_test name)
  add_test(NAME text-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${name}.graphml
      -DTEXT=1
      -DDUMP_TEXT=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/text-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-text-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(text-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(text-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-text-output.txt" TRUE)
endfunction()

add_text_dump_test(comment-transition)
add_text_dump_test(empty-actions)
add_text_dump_test(geometry)
add_text_dump_test(hierarchy)
add_text_dump_test(internal-transition)
add_text_dump_test(label-geometry)
add_text_dump_test(multiline-actions)

# The stack test suite: the undo stack section after an optional script
# (the count, the index and the clean state) vs the good file (see docs/TESTING.md)
function(add_stack_dump_test name diagram)
  set(_script)
  if(ARGC GREATER 2)
    set(_script -DSCRIPT=scripts/${ARGV2}.script)
  endif()
  add_test(NAME stack-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      ${_script}
      -DDUMP_STACK=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/stack-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-stack-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(stack-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_stack_dump_test(hierarchy hierarchy)
add_stack_dump_test(add-elements hierarchy add-elements)

# the tabs tier: a script with the document verbs; the dump carries the tab
# line and the active document, or the script is refused with the exit code
function(add_tabs_test name diagram expected_code)
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/tabs-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/tabs-${name}-output.txt)
  endif()
  add_test(NAME tabs-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/tabs-${name}.script
      -DDUMP_TABS=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(tabs-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_tabs_test(open hierarchy 0)
add_tabs_test(switch hierarchy 0)
add_tabs_test(reopen hierarchy 0)
add_tabs_test(new-document hierarchy 0)
add_tabs_test(copy-paste hierarchy 0)

# the batch mode is English whatever the interface language and the locale
# (EDIT-UI-2): a profile with Russian chosen and a Russian locale change nothing
set(UI_CONFIG_HOME ${CMAKE_CURRENT_BINARY_DIR}/config-ui)
file(WRITE "${UI_CONFIG_HOME}/${CYBERIADA_VENDOR}/${CYBERIADA_APP_NAME}.ini"
  "[interface]\nlanguage=ru\n")
set(UI_ENVIRONMENT ${L0_ENVIRONMENT})
list(FILTER UI_ENVIRONMENT EXCLUDE REGEX "^(XDG_CONFIG_HOME|CYBERIADA_PRO_CONFIG_HOME)=")
list(APPEND UI_ENVIRONMENT "XDG_CONFIG_HOME=${UI_CONFIG_HOME}"
  "CYBERIADA_PRO_CONFIG_HOME=${UI_CONFIG_HOME}" "LANG=ru_RU.UTF-8" "LANGUAGE=ru")
add_test(NAME ui-batch-english
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/hierarchy.graphml
    -DSCRIPT=scripts/ui-batch-english.script
    -DDUMP_TABS=1
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/ui-batch-english.out
    -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/ui-batch-english-output.txt
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(ui-batch-english PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${UI_ENVIRONMENT}")
add_tabs_test(undo hierarchy 0)

# the mode tier (EDIT-MODE-*): the Document menu verbs; the dump carries the tab line
# with the modes, or the script is refused with the exit code
function(add_mode_test name diagram expected_code)
  cmake_parse_arguments(M "INSPECT" "" "" ${ARGN})
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/mode-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/mode-${name}-output.txt)
  endif()
  set(_inspect)
  if(M_INSPECT)
    set(_inspect -DINSPECT=1)
  endif()
  add_test(NAME mode-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/mode-${name}.script
      -DDUMP_TABS=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      ${_inspect} ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(mode-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_mode_test(inspection geometry 0)
add_mode_test(read-only hierarchy 0)
add_mode_test(read-only-reject hierarchy 4)
add_mode_test(leave geometry 0 INSPECT)
add_mode_test(inspection-flag geometry 4 INSPECT)
add_mode_test(fa hierarchy 0)
add_mode_test(fa-undo hierarchy 0)
add_mode_test(fa-open fa-turnstile 0)
add_mode_test(fa-tool-reject fa-turnstile 4)
add_mode_test(new-fa hierarchy 0)
add_mode_test(fa-inspect fa-turnstile 0 INSPECT)

# the text tabs: a text file of texts/ instead of a diagram (EDIT-MODE-13..16)
function(add_text_test name input expected_code)
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/mode-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/mode-${name}-output.txt)
  endif()
  add_test(NAME mode-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=scripts/mode-${name}.script
      -DDUMP_TABS=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(mode-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_text_test(text-open texts/blink.cpp 0)
add_text_test(text-switch texts/blink.cpp 0)
add_text_test(text-reject texts/blink.cpp 4)
add_text_test(text-edit-reject texts/blink.cpp 4)
add_text_test(markdown-ro texts/notes.md 0)
add_text_test(json-open texts/settings.json 0)
add_text_test(json-error texts/broken.json 0)
add_text_test(text-compare texts/diff-target.py 0)
add_text_test(text-compare-whitespace texts/diff-target.py 0)
add_text_test(text-compare-tab texts/diff-target.py 0)
add_text_test(text-compare-reject texts/diff-target.py 4)

# the indentation (EDIT-INDENT-4..10): the course code, Python, JSON, the code blocks of a Markdown
# text re-indented and untabified
add_text_test(indent-region texts/indent-course.cpp 0)
add_text_test(indent-lines texts/indent-course.cpp 0)
add_text_test(indent-python texts/indent-messy.py 0)
add_text_test(indent-json texts/indent-messy.json 0)
add_text_test(indent-with-tabs texts/indent-course.cpp 0)
add_text_test(untabify texts/indent-course.cpp 0)
add_text_test(indent-markdown texts/indent-blocks.md 0)
add_text_test(indent-reject texts/plain-fill.txt 4)
add_text_test(indent-width-reject texts/indent-course.cpp 4)

# the Markdown tools (EDIT-MD-12): a text of texts/ copied into a fresh work dir, so the
# files it inserts are written next to the copy
function(add_markdown_test name input expected_code)
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/md-${name})
  get_filename_component(_file ${input} NAME)
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/md-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/md-${name}-output.txt)
  endif()
  add_test(NAME md-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DCLEAN_DIR=${_work}
      "-DSEED=${CMAKE_CURRENT_SOURCE_DIR}/${input}>${_work}/${_file}"
      -DINPUT=${_work}/${_file}
      -DSCRIPT=scripts/md-${name}.script
      -DDUMP_TABS=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(md-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_markdown_test(insert-image texts/notes.md 0)
add_markdown_test(insert-image-svg-edit-reject texts/notes.md 4)
add_markdown_test(insert-image-untitled-reject texts/notes.md 4)
add_markdown_test(insert-image-option-reject texts/notes.md 4)
add_text_test(markdown-image-diagram-reject diagrams/hierarchy.graphml 4)
add_text_test(markdown-check texts/markdown-broken.md 0)
add_text_test(markdown-check-reject diagrams/hierarchy.graphml 4)
add_text_test(markdown-preview texts/notes.md 0)
add_text_test(markdown-preview-reject texts/notes.md 4)
add_markdown_test(insert-diagram texts/notes.md 0)
add_markdown_test(insert-diagram-reject texts/notes.md 4)
add_markdown_test(update-diagram-images-reject texts/notes.md 4)
add_markdown_test(insert-link texts/notes.md 0)
add_markdown_test(insert-link-reject texts/notes.md 4)
add_markdown_test(fill-paragraph texts/markdown-fill.md 0)
add_markdown_test(fill-text-width texts/markdown-fill.md 0)
add_markdown_test(unfill-paragraph texts/markdown-fill.md 0)
add_markdown_test(fill-plain texts/plain-fill.txt 0)
add_markdown_test(fill-reject texts/markdown-fill.md 4)
add_markdown_test(fill-text-width-reject texts/markdown-fill.md 4)
add_markdown_test(insert-formula texts/notes.md 0)
add_markdown_test(insert-formula-untitled texts/notes.md 0)
add_markdown_test(insert-formula-reject texts/notes.md 4)
add_markdown_test(edit-formula texts/markdown-formula.md 0)
add_markdown_test(edit-formula-reject texts/markdown-formula.md 4)

# the disk check (EDIT-DOC-13..18): a diagram copied into a fresh work dir as h.graphml,
# the script run there, so a second tab can write the file of the first one
function(add_disk_test name input expected_code)
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/disk-${name})
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/disk-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/disk-${name}-output.txt)
  endif()
  add_test(NAME disk-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DCLEAN_DIR=${_work}
      "-DSEED=${CMAKE_CURRENT_SOURCE_DIR}/${input}>${_work}/h.graphml"
      -DINPUT=h.graphml
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/disk-${name}.script
      -DDUMP_TABS=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${_work}
      ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(disk-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_disk_test(reload diagrams/hierarchy.graphml 0)
add_disk_test(clean-keep diagrams/hierarchy.graphml 0)
add_disk_test(edited diagrams/hierarchy.graphml 0)
add_disk_test(keep diagrams/hierarchy.graphml 0)
add_disk_test(answer-reload diagrams/hierarchy.graphml 0)
add_disk_test(compare diagrams/hierarchy.graphml 0)
add_disk_test(save-reject diagrams/hierarchy.graphml 4)
add_disk_test(answer-reject diagrams/hierarchy.graphml 4)

# the git cases (EDIT-GIT-21/22, docs/TESTING.md, Git): the repository of the case made in a
# fresh work dir by its setup, the input opened there; only with git 2.23 or later
find_program(GIT_EXECUTABLE git)
set(EDITOR_TEST_GIT OFF)
if(GIT_EXECUTABLE)
  execute_process(COMMAND ${GIT_EXECUTABLE} --version OUTPUT_VARIABLE _git_version ERROR_QUIET)
  string(REGEX MATCH "[0-9]+\\.[0-9]+" _git_version "${_git_version}")
  if(_git_version AND NOT _git_version VERSION_LESS 2.23)
    set(EDITOR_TEST_GIT ON)
  endif()
endif()
function(add_git_test name input expected_code)
  if(NOT EDITOR_TEST_GIT)
    return()
  endif()
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/git-${name})
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/git-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/git-${name}-output.txt)
  endif()
  set(_script)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/git-${name}.script)
    set(_script -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/git-${name}.script)
  endif()
  add_test(NAME git-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DGIT=${GIT_EXECUTABLE}
      -DCLEAN_DIR=${_work}
      -DGIT_SETUP=${CMAKE_CURRENT_SOURCE_DIR}/scripts/git-${name}.setup
      -DTESTS_DIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DINPUT=${input}
      ${_script}
      -DDUMP_TABS=1
      -DDUMP_REPOSITORY=1
      -DDUMP_HISTORY=1
      -DNO_DUMP=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${_work}
      ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(git-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_git_test(status h.graphml 0)
add_git_test(unborn notes.md 0)
add_git_test(detached h.graphml 0)
add_git_test(rename h.graphml 0)
add_git_test(conflict h.graphml 0)
add_git_test(none h.graphml 0)
add_git_test(untitled h.graphml 0)
add_git_test(refresh h.graphml 0)
add_git_test(refresh-reject h.graphml 4)
add_git_test(ignored h.graphml 0)
add_git_test(repository-reject h.graphml 4)
add_git_test(stage h.graphml 0)
add_git_test(unstage h.graphml 0)
add_git_test(unstage-unborn notes.md 0)
add_git_test(discard h.graphml 0)
add_git_test(mv h.graphml 0)
add_git_test(mv-reject h.graphml 4)
add_git_test(rm h.graphml 0)
add_git_test(commit h.graphml 0)
add_git_test(commit-amend h.graphml 0)
add_git_test(commit-reject h.graphml 4)
add_git_test(compare h.graphml 0)
add_git_test(compare-text h.graphml 0)
add_git_test(compare-reject h.graphml 4)
add_git_test(compare-unsupported h.graphml 4)
add_git_test(history old.graphml 0)
add_git_test(switch h.graphml 0)
add_git_test(switch-reject h.graphml 4)
add_git_test(switch-saved h.graphml 0)
add_git_test(switch-merging-reject h.graphml 4)
add_git_test(branch h.graphml 0)
add_git_test(branch-from h.graphml 0)
add_git_test(branch-delete h.graphml 0)
add_git_test(branch-delete-reject h.graphml 4)
# the remotes on a bare repository beside the work dir, another user in a clone (EDIT-GIT-24..27)
add_git_test(fetch h.graphml 0)
add_git_test(fetch-reject h.graphml 4)
add_git_test(pull h.graphml 0)
add_git_test(pull-merge h.graphml 0)
add_git_test(pull-conflict h.graphml 0)
add_git_test(push h.graphml 0)
add_git_test(push-new h.graphml 0)
add_git_test(push-reject h.graphml 4)
# the merge, its review and its conflicts (EDIT-GIT-28..31)
add_git_test(merge-ff h.graphml 0)
add_git_test(merge h.graphml 0)
add_git_test(merge-conflict h.graphml 0)
add_git_test(merge-take h.graphml 0)
add_git_test(merge-abort h.graphml 0)
add_git_test(merge-reject h.graphml 4)
add_text_test(text-fill-reject texts/blink.cpp 4)

# the outline of the active Markdown tab after the script, the == outline section alone
# (EDIT-MD-17); the script edits the text in memory only
function(add_outline_test name input)
  set(_script)
  if(ARGC GREATER 2)
    set(_script -DSCRIPT=scripts/${ARGV2}.script)
  endif()
  add_test(NAME ${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      ${_script}
      -DDUMP_OUTLINE=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_outline_test(md-outline texts/outline.md)
add_outline_test(md-outline-edited texts/outline.md md-outline-edited)
add_outline_test(md-outline-none diagrams/hierarchy.graphml)

# the quantities of the project framed in the active Markdown tab, the == quantities section alone
# (EDIT-DATA-2)
function(add_quantities_test name input)
  add_test(NAME quantities-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DDUMP_QUANTITIES=1
      -DELEMENT_PATH=../elements
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/quantities-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/quantities-${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(quantities-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

# the rendered formulas have their frames with JKQTMathText only
if(CYBERIADA_WITH_MATH)
  add_quantities_test(page projects/data/docs/ontology.md)
endif()
add_quantities_test(outside texts/notes.md)
add_quantities_test(none diagrams/hierarchy.graphml)

# the element library of the active tab's file (EDIT-PROJ-8, EDIT-PROJ-11): the search path
# by --element-path, the definitions with their findings, a project overriding the shipped one
function(add_elements_test name input paths)
  add_test(NAME ${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DELEMENT_PATH=${paths}
      -DDUMP_ELEMENTS=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_elements_test(elements-shipped diagrams/hierarchy.graphml ../elements)
add_elements_test(elements-broken diagrams/hierarchy.graphml elements/broken)
add_elements_test(elements-project elements/project/CYBERIADA.md ../elements)

# the platform descriptions of --platform-path or of the plugins with the project HAL of the tab's
# file, the broken ones with their findings (EDIT-PROJ-10, EDIT-PLUG-67); what the active program or
# architecture sees (EDIT-PROJ-13)
function(add_platforms_test name input)
  cmake_parse_arguments(P "CONTEXT" "SCRIPT" "PATHS;PLUGINS" ${ARGN})
  set(_vars)
  if(P_SCRIPT)
    list(APPEND _vars -DSCRIPT=${P_SCRIPT})
  endif()
  if(P_PATHS)
    string(REPLACE ";" "|" _paths "${P_PATHS}")
    list(APPEND _vars "-DPLATFORM_PATH=${_paths}")
  endif()
  if(P_PLUGINS)
    list(APPEND _vars -DPLUGIN_PATH=${P_PLUGINS} -DLIST_PLUGINS=1)
  endif()
  if(P_CONTEXT)
    list(APPEND _vars -DDUMP_CONTEXT=1)
  else()
    list(APPEND _vars -DDUMP_PLATFORMS=1)
  endif()
  add_test(NAME ${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DELEMENT_PATH=../elements
      ${_vars}
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_platforms_test(platforms-project projects/box/box.graphml PATHS platforms/good)
add_platforms_test(platforms-broken diagrams/hierarchy.graphml PATHS platforms/broken platforms/good)
add_platforms_test(platforms-plugin diagrams/hierarchy.graphml PLUGINS plugins/platforms)
add_platforms_test(context-program projects/box/box.graphml CONTEXT PATHS platforms/good)
add_platforms_test(context-arch diagrams/arch-voltmeter.graphml CONTEXT PATHS platforms/good)
# no platform, and a platform nobody describes
add_platforms_test(context-series projects/series/circuit-arch.graphml CONTEXT PATHS platforms/good)
add_platforms_test(context-wiring projects/sync/box-arch.graphml CONTEXT PATHS platforms/good)
add_platforms_test(context-none diagrams/hierarchy.graphml CONTEXT PATHS platforms/good)
add_platforms_test(context-unknown projects/box/box.graphml CONTEXT PATHS platforms/broken)

# the project of the active tab's file (EDIT-PROJ-1, EDIT-PROJ-9, EDIT-PROJ-12): the entries of
# CYBERIADA.md with the findings PROJ-1..4, the check of its tab; none outside a project
function(add_project_test name input)
  set(_script)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/project-${name}.script)
    set(_script -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/project-${name}.script)
  endif()
  add_test(NAME project-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      ${_script}
      -DDUMP_PROJECT=1
      -DNO_DUMP=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/project-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/project-${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(project-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_project_test(check projects/findings/CYBERIADA.md)
# a file of the project's own folder, and one outside any project
add_project_test(program projects/findings/box.graphml)
add_project_test(none diagrams/hierarchy.graphml)

# the events and the methods of a program, the aliases and their edits (EDIT-PROJ-16..18); the uses
# in --dump-context
set(_instrument projects/interface/instrument.graphml)
add_platforms_test(interface-context ${_instrument} CONTEXT PATHS platforms/good)
add_platforms_test(interface-aliases ${_instrument} CONTEXT PATHS platforms/good
                   SCRIPT scripts/interface-edit.script)
function(add_interface_test name input good)
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0 -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/interface-${name}.out
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${good})
  endif()
  set(_script)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/interface-${name}.script)
    set(_script -DSCRIPT=scripts/interface-${name}.script)
  endif()
  add_test(NAME interface-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DELEMENT_PATH=../elements
      -DPLATFORM_PATH=platforms/good
      ${_script}
      ${_result}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(interface-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(interface-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/${good}" FALSE)
endfunction()
add_interface_test(read ${_instrument} interface-output.txt)
add_interface_test(edit ${_instrument} interface-edit-output.txt)
add_interface_test(insert ${_instrument} interface-insert-output.txt)
add_interface_test(undo ${_instrument} interface-output.txt)
add_interface_test(remove projects/interface/logger.graphml interface-remove-output.txt)
foreach(case identifier reserved module listed twice alias event rename unknown none method)
  add_interface_test(${case}-reject ${_instrument} none)
endforeach()

# F7 and Check Project (EDIT-PROJ-6, EDIT-PROJ-13, EDIT-ARCH-15, EDIT-MODE-9): a case per rule in
# projects/faults/, nothing in projects/box/; an edited tab; refused without a platform or a project
function(add_check_test name input)
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/check-${name}-output.txt)
  endif()
  add_test(NAME check-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-${name}.script
      -DELEMENT_PATH=../elements
      -DPLATFORM_PATH=platforms/good
      -DNO_DUMP=1
      ${_result}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/check-${name}.out
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(check-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_check_test(faults projects/faults/CYBERIADA.md)
add_check_test(clean projects/box/CYBERIADA.md)
add_check_test(arch projects/faults/parts-arch.graphml)
add_check_test(series projects/series/circuit-arch.graphml)
add_check_test(timers projects/timers/faulty-arch.graphml)
add_check_test(ports projects/ports/faulty-arch.graphml)
add_check_test(blocks projects/blocks/faulty-blocks.graphml)
# a block diagram and the circuit implementing it (EDIT-ARCH-40): clean, by F7 and Check Project; a
# pair with its faults, in a folder of no project; implements/ of no file, of a circuit, in a block
# diagram
add_check_test(circuit projects/blocks/box-circuit.graphml)
add_check_test(blocks-project projects/blocks/box-blocks.graphml)
foreach(case blocks circuit lost wrong odd)
  add_check_test(pair-${case} projects/pair/pair-${case}.graphml)
endforeach()
# the stored bends of a wire go through two blocks
add_check_test(wire diagrams/arch-semaphore.graphml)
add_check_test(program projects/faults/events.graphml)
add_check_test(typed projects/faults/typed.graphml)
# PROG-3, PROG-5: an event of a pin that is a port of the board
add_check_test(pins projects/faults/pins.graphml)
add_check_test(aliases projects/faults/aliases.graphml)
add_check_test(interface projects/interface/CYBERIADA.md)
add_check_test(automaton projects/faults/automaton.graphml)
# PROG-6: the names declared nowhere (stage 8g)
add_check_test(names projects/names/meter.graphml)
add_check_test(edited projects/box/box-arch.graphml)
add_check_test(unsaved diagrams/hierarchy.graphml)
# the data descriptions (docs/DATA.md, Checks): a case per rule of the values, the programs and the
# format; F7 in a description, in a program, outside a project
add_check_test(data projects/data/CYBERIADA.md)
add_check_test(data-values projects/data/values.json)
add_check_test(data-broken projects/data/broken.json)
add_check_test(data-program projects/data/meter.graphml)
add_check_test(data-alone texts/measurements.json)
add_check_test(data-ontology projects/ontology/CYBERIADA.md)
add_check_test(data-pages projects/ontology/more.json)
add_check_test(data-calibration projects/calibrated/CYBERIADA.md)
add_check_test(json-reject texts/settings.json)
add_check_test(undescribed-reject diagrams/hierarchy.graphml)
add_check_test(outside-reject diagrams/hierarchy.graphml)

# Sync Configuration... (EDIT-PROJ-7, EDIT-PROJ-14): every kind of row in projects/sync/, the rows
# applied, undone, of edited tabs, of a read-only program; DUMP adds the changed program
function(add_sync_test name input)
  cmake_parse_arguments(SYNC "DUMP" "" "" ${ARGN})
  set(_dump -DNO_DUMP=1)
  if(SYNC_DUMP)
    set(_dump -DDUMP_TABS=1)
  endif()
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0 -DDUMP_PROJECT=1
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/sync-${name}-output.txt)
  endif()
  add_test(NAME sync-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/sync-${name}.script
      -DELEMENT_PATH=../elements
      -DPLATFORM_PATH=platforms/good
      ${_dump}
      ${_result}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/sync-${name}.out
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(sync-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(sync-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/sync-${name}-output.txt" FALSE)
endfunction()

add_sync_test(dry projects/sync/CYBERIADA.md)
add_sync_test(apply projects/sync/logger.graphml DUMP)
add_sync_test(undo projects/sync/box.graphml)
add_sync_test(edited projects/sync/box-arch.graphml)
# the timers of a board, both ways (EDIT-PROJ-15)
add_sync_test(timers projects/timers/CYBERIADA.md)
add_sync_test(timers-undo projects/timers/CYBERIADA.md)
# the built-ins and the ports
add_sync_test(ports projects/ports/CYBERIADA.md)
add_sync_test(read-only projects/sync/CYBERIADA.md)
# the constants of the data written and kept (EDIT-PROJ-19)
add_sync_test(names projects/names/meter.graphml DUMP)
add_sync_test(argument-reject projects/sync/CYBERIADA.md)
add_sync_test(outside-reject diagrams/hierarchy.graphml)

# the table of a data description, its verbs and the dump (EDIT-DATA-9..13): the tabs, then the
# rows of the active one
function(add_data_test name input)
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4 -DNO_DUMP=1)
  else()
    set(_result -DEXPECTED=0 -DDUMP_TABS=1
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/data-${name}-output.txt)
  endif()
  add_test(NAME data-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/data-${name}.script
      -DELEMENT_PATH=../elements
      -DPLATFORM_PATH=platforms/good
      ${_result}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/data-${name}.out
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(data-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_data_test(table projects/data/values.json)
add_data_test(edit projects/sync/data.json)
add_data_test(text projects/sync/data.json)
add_data_test(delete projects/sync/data.json)
add_data_test(stores projects/sync/data.json)
add_data_test(sync projects/sync/data.json)
add_data_test(compare projects/sync/data.json)
add_data_test(read-only-reject projects/sync/data.json)
# the rows In the programs bound (EDIT-DATA-17)
add_data_test(names projects/names/data.json)
add_data_test(names-reject projects/names/data.json)
add_data_test(kind-reject projects/sync/data.json)
add_data_test(store-reject projects/sync/data.json)
add_data_test(mode-reject projects/sync/data.json)
# the data updated from the ontology (EDIT-DATA-15, 16)
add_data_test(update-dry projects/ontology/CYBERIADA.md)
add_data_test(update-apply projects/ontology/values.json)
add_data_test(update-add projects/ontology/values.json)
add_data_test(update-value-reject projects/ontology/values.json)
add_data_test(update-unknown-reject projects/ontology/values.json)
add_data_test(update-kind-reject projects/ontology/values.json)
add_data_test(update-unit-reject projects/ontology/values.json)
add_data_test(update-symbol-reject projects/ontology/values.json)
add_data_test(update-id-reject projects/ontology/values.json)
add_data_test(update-outside-reject diagrams/hierarchy.graphml)
add_data_test(text-reject texts/settings.json)
add_data_test(diagram-reject projects/sync/box.graphml)

# the implicit view of a program, the architecture that runs it, the refusals (EDIT-ARCH-16,
# EDIT-PROJ-3); an input of a seed runs in a fresh folder, where the files are made
function(add_implicit_test name input)
  cmake_parse_arguments(IMPLICIT "" "SEED;FOLDER" "" ${ARGN})
  set(_where -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR})
  if(IMPLICIT_SEED)
    set(_work ${CMAKE_CURRENT_BINARY_DIR}/implicit-${name})
    set(_where -DWORKDIR=${_work} -DCLEAN_DIR=${_work}
      "-DSEED=${CMAKE_CURRENT_SOURCE_DIR}/${IMPLICIT_SEED}>${_work}/${input}")
    if(IMPLICIT_FOLDER)
      list(APPEND _where -DMARKERS=${_work}/${IMPLICIT_FOLDER})
    endif()
  endif()
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0
                -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/implicit-${name}.out
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/implicit-${name}-output.txt)
  endif()
  add_test(NAME implicit-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/implicit-${name}.script
      -DELEMENT_PATH=${CMAKE_CURRENT_SOURCE_DIR}/../elements
      -DPLATFORM_PATH=${CMAKE_CURRENT_SOURCE_DIR}/platforms/good
      -DDUMP_TABS=1
      ${_where}
      ${_result}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(implicit-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(implicit-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/implicit-${name}-output.txt" FALSE)
endfunction()

add_implicit_test(view projects/implicit/game.graphml)
add_implicit_test(runs projects/box/box.graphml)
# an LED whose cathode is on the pin, by its activeLow/ 1 (EDIT-PROJ-14)
add_implicit_test(low projects/implicit/low.graphml)
add_implicit_test(ports projects/implicit/ports.graphml)
add_implicit_test(create siren.graphml SEED projects/implicit/game.graphml)
add_implicit_test(create-named siren.graphml SEED projects/implicit/game.graphml FOLDER inner)
add_implicit_test(create-reject notes.graphml SEED projects/implicit/game.graphml)
add_implicit_test(create-key-reject projects/implicit/game.graphml)
add_implicit_test(none-reject diagrams/hierarchy.graphml)
add_implicit_test(create-none-reject diagrams/hierarchy.graphml)
add_implicit_test(edit-reject projects/implicit/game.graphml)
add_implicit_test(writable-reject projects/implicit/game.graphml)
add_implicit_test(save-reject projects/implicit/game.graphml)

# a project made in a fresh folder and one made inside it, or refused (EDIT-PROJ-4/5)
function(add_new_project_test name expected_code)
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/project-${name})
  set(_good)
  if(expected_code EQUAL 0)
    set(_good -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/project-${name}.out
              -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/project-${name}-output.txt)
  endif()
  add_test(NAME project-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DCLEAN_DIR=${_work}
      "-DSEED=${CMAKE_CURRENT_SOURCE_DIR}/texts/notes.md>${_work}/notes.md"
      -DINPUT=notes.md
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/project-${name}.script
      -DELEMENT_PATH=${CMAKE_CURRENT_SOURCE_DIR}/../elements
      -DDUMP_TABS=1
      -DDUMP_PROJECT=1
      -DNO_DUMP=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${_work}
      ${_good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(project-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_new_project_test(new 0)
foreach(_refused open new-name new-full new-board new-part new-key)
  add_new_project_test(${_refused}-reject 4)
endforeach()

# an architecture read with the shipped library (EDIT-ARCH-1/2/4/6/17, stage 3): the dump of the
# document and the items (the virtual ports, the routes, the nets) and the render
function(add_arch_test name)
  add_test(NAME arch-dump-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/arch-${name}.graphml
      -DELEMENT_PATH=../elements
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/arch-dump-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${name}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  add_test(NAME arch-render-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/arch-${name}.graphml
      -DELEMENT_PATH=../elements
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/arch-render-${name}.png
      -DIMAGE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${name}-render.png
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(arch-dump-${name} arch-render-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(arch-dump-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${name}-output.txt" FALSE)
  _cyb_mark_render(arch-render-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${name}-render.png" FALSE)
endfunction()

# the seven examples of cyberiadaml-compat-tests fixtures/arch, an unknown type, a run chip and
# the systems of every state of their architecture: read, missing, unreadable, another kind, a
# cycle, none (EDIT-ARCH-19)
foreach(diagram min levels links voltmeter hsmbox systems instrument unknown run references)
  add_arch_test(${diagram})
endforeach()

# the texts: the titles, the parameters, the port names, the labels; leads: those of narrow
# blocks beside the leads of their top ports; semaphore: the names beside the symbols
foreach(diagram links leads semaphore)
  add_test(NAME arch-render-${diagram}-text
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/arch-${diagram}.graphml
      -DELEMENT_PATH=../elements
      -DTEXT=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/arch-render-${diagram}-text.png
      -DIMAGE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${diagram}-text-render.png
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(arch-render-${diagram}-text PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(arch-render-${diagram}-text "${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${diagram}-text-render.png" TRUE)
endforeach()

# the edits refused with their reasons (docs/ARCH.md, Editing; EDIT-ARCH-17, exit 4): another
# mode, a state machine tool or verb, a taken id, the metainformation, a wire moved, a forbidden
# wire, an end moved to one or onto its wire, a wire of no bends routed again, a bad value, an unknown type, a read-only tab, an element tool of no type, the clipboard,
# a selected port deleted, an architecture inside itself or of a symbol, the level of the whole
# diagram beside the bands, a boundary port of another kind, a comment link to the metainformation
function(add_arch_reject_test case)
  set(_input links)
  if(ARGN)
    set(_input ${ARGN})
  endif()
  add_test(NAME arch-${case}-reject
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/arch-${_input}.graphml
      -DELEMENT_PATH=../elements
      -DSCRIPT=scripts/arch-${case}-reject.script
      -DEXPECTED=4
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(arch-${case}-reject PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

# the parts of a board (EDIT-ARCH-32..34), of a project whose platform has them: the edits with the
# execution context, all undone, the gestures, the drawing; the refusals
function(add_arch_parts_test group name input good)
  cmake_parse_arguments(PARTS "IMAGE;CONTEXT" "" "" ${ARGN})
  set(_script -DSCRIPT=scripts/arch-${group}-${name}.script)
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  elseif(PARTS_IMAGE)
    set(_result -DEXPECTED=0 -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/arch-${group}-${name}.png
                -DIMAGE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${good})
  else()
    set(_result -DEXPECTED=0 -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/arch-${group}-${name}.out
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${good})
    if(PARTS_CONTEXT)
      list(APPEND _result -DDUMP_CONTEXT=1)
    endif()
  endif()
  add_test(NAME arch-${group}-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DELEMENT_PATH=../elements
      -DPLATFORM_PATH=platforms/good
      ${_script}
      ${_result}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(arch-${group}-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(arch-${group}-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/${good}" FALSE)
endfunction()

set(_lamp projects/timers/lamp-arch.graphml)
add_arch_parts_test(timers read ${_lamp} arch-timers-output.txt)
add_arch_parts_test(timers edit ${_lamp} arch-timers-edit-output.txt)
add_arch_parts_test(timers undo ${_lamp} arch-timers-output.txt)
add_arch_parts_test(timers gesture ${_lamp} arch-timers-gesture-output.txt)
add_arch_parts_test(timers context ${_lamp} arch-timers-context-output.txt CONTEXT)
# the board selected: no + in an export
add_arch_parts_test(timers render ${_lamp} arch-timers-render.png IMAGE)
foreach(case type taken element module builtin formal board id record)
  add_arch_parts_test(timers ${case}-reject ${_lamp} none)
endforeach()
# the built-ins and the ports of a board (EDIT-ARCH-33, EDIT-ARCH-34)
set(_glow projects/ports/glow-arch.graphml)
add_arch_parts_test(ports read ${_glow} arch-ports-output.txt)
add_arch_parts_test(ports edit ${_glow} arch-ports-edit-output.txt)
add_arch_parts_test(ports undo ${_glow} arch-ports-output.txt)
add_arch_parts_test(ports gesture ${_glow} arch-ports-gesture-output.txt)
add_arch_parts_test(ports context ${_glow} arch-ports-context-output.txt CONTEXT)
add_arch_parts_test(ports render ${_glow} arch-ports-render.png IMAGE)
foreach(case twice unknown pin no-pin capability taken builtin-rename type)
  add_arch_parts_test(ports ${case}-reject ${_glow} none)
endforeach()
add_arch_parts_test(ports limit-reject projects/ports/pad-arch.graphml none)
# the servos and the PWM outputs counted together, a pad of the wrong pin
add_arch_parts_test(ports group-reject projects/ports/pad-arch.graphml none)
add_arch_parts_test(ports touch-reject projects/ports/pad-arch.graphml none)
# a block diagram (EDIT-ARCH-38): as read, edited, undone, its context, drawn; the refusals
set(_blocks projects/blocks/box-blocks.graphml)
add_arch_parts_test(blocks read ${_blocks} arch-blocks-output.txt)
add_arch_parts_test(blocks edit ${_blocks} arch-blocks-edit-output.txt)
add_arch_parts_test(blocks undo ${_blocks} arch-blocks-output.txt)
add_arch_parts_test(blocks context ${_blocks} arch-blocks-context-output.txt CONTEXT)
add_arch_parts_test(blocks render ${_blocks} arch-blocks-render.png IMAGE)
foreach(case element junction point bus scheme tool element-tool implements)
  add_arch_parts_test(blocks ${case}-reject ${_blocks} none)
endforeach()
# a circuit implementing the block diagram (EDIT-ARCH-39): as read, the records drawn from the block
# diagram, edited, undone, implements/ removed, its context, drawn, the gestures on what it does not
# own refused; the refusals
set(_circuit projects/blocks/box-circuit.graphml)
add_arch_parts_test(circuit read ${_circuit} arch-circuit-output.txt)
add_arch_parts_test(circuit edit ${_circuit} arch-circuit-edit-output.txt)
add_arch_parts_test(circuit undo ${_circuit} arch-circuit-output.txt)
add_arch_parts_test(circuit implements ${_circuit} arch-circuit-implements-output.txt)
add_arch_parts_test(circuit gesture ${_circuit} arch-circuit-output.txt)
add_arch_parts_test(circuit context ${_circuit} arch-circuit-context-output.txt CONTEXT)
add_arch_parts_test(circuit render ${_circuit} arch-circuit-render.png IMAGE)
foreach(case param title run part timer meta self)
  add_arch_parts_test(circuit ${case}-reject ${_circuit} none)
endforeach()

# Sync Schemes..., Create Circuit... and Create Block Diagram... (EDIT-ARCH-41, EDIT-ARCH-42): DUMP the
# active tab, PROJECT the overview, SEED the src>dst files of a fresh work dir (the tests write there)
function(add_schemes_test name input)
  cmake_parse_arguments(SCHEMES "DUMP;PROJECT" "" "SEED" ${ARGN})
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/schemes-${name})
  set(_where -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR})
  if(SCHEMES_SEED)
    set(_seeds)
    foreach(_pair ${SCHEMES_SEED})
      string(REPLACE ">" ";" _ends "${_pair}")
      list(GET _ends 0 _src)
      list(GET _ends 1 _dst)
      list(APPEND _seeds "${CMAKE_CURRENT_SOURCE_DIR}/${_src}>${_work}/${_dst}")
    endforeach()
    string(REPLACE ";" "|" _seeds "${_seeds}")
    set(_where -DWORKDIR=${_work} -DCLEAN_DIR=${_work} "-DSEED=${_seeds}")
  endif()
  set(_dump -DNO_DUMP=1)
  if(SCHEMES_DUMP)
    set(_dump)
  endif()
  if(SCHEMES_PROJECT)
    list(APPEND _dump -DDUMP_PROJECT=1)
  endif()
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0 -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/schemes-${name}.out
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/schemes-${name}-output.txt)
  endif()
  add_test(NAME schemes-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/schemes-${name}.script
      -DELEMENT_PATH=${CMAKE_CURRENT_SOURCE_DIR}/../elements
      -DPLATFORM_PATH=${CMAKE_CURRENT_SOURCE_DIR}/platforms/good
      -DDUMP_TABS=1
      ${_dump}
      ${_where}
      ${_result}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(schemes-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(schemes-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/schemes-${name}-output.txt" FALSE)
endfunction()

# the rows of a pair from either file, applied to both tabs, undone, of a read-only tab; a pair that
# agrees; the refusals
set(_pair projects/pair/pair-blocks.graphml)
add_schemes_test(dry ${_pair})
add_schemes_test(apply ${_pair} DUMP)
add_schemes_test(apply-circuit ${_pair} DUMP)
add_schemes_test(undo ${_pair} DUMP)
add_schemes_test(read-only ${_pair})
add_schemes_test(agree projects/blocks/box-blocks.graphml)
add_schemes_test(none-reject projects/blocks/faulty-blocks.graphml)
add_schemes_test(argument-reject ${_pair})
# a circuit of a block diagram and a block diagram of a circuit, in a project seeded from the
# examples: linked, the circuit the other gets, undone, not linked; the refusals
set(_seed projects/schemes/CYBERIADA.md>CYBERIADA.md projects/sync/box-arch.graphml>box-arch.graphml
          projects/sync/box.graphml>box.graphml projects/pair/pair-blocks.graphml>lamp-blocks.graphml)
set(_box projects/blocks/box-blocks.graphml>box-blocks.graphml
         projects/blocks/box-circuit.graphml>box-circuit.graphml)
add_schemes_test(create-circuit lamp-blocks.graphml SEED ${_seed} DUMP PROJECT)
add_schemes_test(create-blocks box-arch.graphml SEED ${_seed} DUMP PROJECT)
add_schemes_test(create-blocks-circuit box-arch.graphml SEED ${_seed} DUMP)
add_schemes_test(create-undo box-arch.graphml SEED ${_seed} DUMP)
add_schemes_test(create-named lamp-blocks.graphml SEED ${_seed} PROJECT)
add_schemes_test(create-exists-reject lamp-blocks.graphml SEED ${_seed})
add_schemes_test(create-scheme-reject box-arch.graphml SEED ${_seed})
add_schemes_test(create-unsaved-reject lamp-blocks.graphml SEED ${_seed})
add_schemes_test(create-implemented-reject box-blocks.graphml SEED ${_box})
add_schemes_test(create-implements-reject box-circuit.graphml SEED ${_box})
# Sync Configuration of a block diagram: the active level of the circuit implementing it, none alone
add_schemes_test(sync box-arch.graphml SEED ${_seed})
add_schemes_test(sync-alone low.graphml SEED projects/schemes/alone/CYBERIADA.md>CYBERIADA.md
                 projects/implicit/low.graphml>low.graphml)

foreach(case mode tool rename delete move state wire param type read-only element-tool clipboard
        rewire rewire-itself route delete-port architecture-self architecture-virtual level-mark mark-time boundary-wire
        subject)
  add_arch_reject_test(${case})
endforeach()
add_arch_reject_test(level-beside-mark instrument)
add_arch_reject_test(new-scheme)

# the edits of an architecture (docs/ARCH.md, Editing; EDIT-ARCH-8..13/17): the dump after a script
function(add_arch_edit_test name input good)
  add_test(NAME arch-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${input}.graphml
      -DELEMENT_PATH=../elements
      -DSCRIPT=scripts/arch-${name}.script
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/arch-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${good}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(arch-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(arch-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/${good}" FALSE)
endfunction()

add_arch_edit_test(edit-elements arch-min arch-edit-elements-output.txt)
add_arch_edit_test(edit-wires arch-min arch-edit-wires-output.txt)
add_arch_edit_test(edit-levels arch-levels arch-edit-levels-output.txt)
# every edit undone: the document as read
add_arch_edit_test(edit-undo arch-min arch-min-output.txt)
# File > New > Architecture...: the new tab with its board, edited
add_arch_edit_test(new arch-min arch-new-output.txt)
# the same of no platform, with a boundary port and a system (EDIT-ARCH-1/19)
add_arch_edit_test(new-systems arch-min arch-new-systems-output.txt)
# a new block diagram (EDIT-ARCH-43)
add_arch_edit_test(new-blocks arch-min arch-new-blocks-output.txt)
# the architecture of a system given, changed and removed, the level of the diagram (EDIT-ARCH-19/20)
add_arch_edit_test(edit-systems arch-systems arch-edit-systems-output.txt)
# the tools and the drags of the canvas (stage 4c, docs/ARCH.md, Input): the dump after the gestures
add_arch_edit_test(gesture-place arch-min arch-gesture-place-output.txt)
add_arch_edit_test(gesture-drag arch-min arch-gesture-drag-output.txt)
# a drag from a link icon moves the block, its file not opened (EDIT-ARCH-18)
add_arch_edit_test(gesture-link arch-run arch-gesture-link-output.txt)
add_arch_edit_test(gesture-wire arch-min arch-gesture-wire-output.txt)
add_arch_edit_test(gesture-levels arch-levels arch-gesture-levels-output.txt)
add_arch_edit_test(gesture-delete arch-min arch-gesture-delete-output.txt)
# a double click on a junction (EDIT-ARCH-10)
add_arch_edit_test(gesture-junction arch-semaphore arch-gesture-junction-output.txt)
# the gestures on the grid (EDIT-ARCH-23)
add_arch_edit_test(gesture-snap arch-min arch-gesture-snap-output.txt)
add_arch_edit_test(gesture-snap-tools arch-min arch-gesture-snap-tools-output.txt)
add_arch_edit_test(gesture-snap-levels arch-levels arch-gesture-snap-levels-output.txt)
# the ends of a wire moved by the verb and by its handles (EDIT-ARCH-24)
add_arch_edit_test(edit-rewire arch-links arch-edit-rewire-output.txt)
add_arch_edit_test(gesture-rewire arch-min arch-gesture-rewire-output.txt)
# the end segments dragged, the stored bends dropped (EDIT-ARCH-9, EDIT-ARCH-29)
add_arch_edit_test(gesture-segment arch-semaphore arch-gesture-segment-output.txt)
add_arch_edit_test(edit-route arch-semaphore arch-edit-route-output.txt)
# the links of the comments by the verbs and by the handles (EDIT-ARCH-25)
add_arch_edit_test(edit-links arch-links arch-edit-links-output.txt)
add_arch_edit_test(gesture-links arch-links arch-gesture-links-output.txt)
# the borders of the blocks, the bands and the comments dragged (EDIT-ARCH-28)
add_arch_edit_test(gesture-resize arch-semaphore arch-gesture-resize-output.txt)
add_arch_edit_test(gesture-resize-snap arch-semaphore arch-gesture-resize-snap-output.txt)
add_arch_edit_test(gesture-resize-levels arch-levels arch-gesture-resize-levels-output.txt)
add_arch_edit_test(gesture-resize-comment arch-links arch-gesture-resize-comment-output.txt)
# a drag undone: the document as read
add_arch_edit_test(gesture-undo arch-min arch-min-output.txt)

# the edits written and the copy reopened (EDIT-ARCH-14)
add_test(NAME arch-edit-save
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/arch-min.graphml
    -DELEMENT_PATH=../elements
    -DSCRIPT=scripts/arch-edit-save.script
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/arch-edit-save.graphml
    -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/arch-edit-saved.graphml
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(arch-edit-save PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${L0_ENVIRONMENT}")

# the run chip opens its program in a tab by a double click (EDIT-ARCH-13) and by a click
# (EDIT-ARCH-18), in a read-only tab too
foreach(case open link link-read-only)
  add_test(NAME arch-${case}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/arch-run.graphml
      -DELEMENT_PATH=../elements
      -DSCRIPT=scripts/arch-${case}.script
      -DDUMP_TABS=1
      -DNO_DUMP=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/arch-${case}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/arch-${case}-output.txt
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(arch-${case} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endforeach()
# Save As writes the document as read and the copy reopens (EDIT-ARCH-14)
add_test(NAME arch-save
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/arch-links.graphml
    -DELEMENT_PATH=../elements
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/arch-save.graphml
    -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/arch-links-saved.graphml
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(arch-save PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${L0_ENVIRONMENT}")

# the export of a text tab: a Markdown text to PDF only (EDIT-MODE-16/18)
function(add_text_export_test name input output expected_code)
  set(_magic)
  if(expected_code EQUAL 0)
    set(_magic -DPDF_MAGIC=1)
  endif()
  add_test(NAME mode-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DEXPECTED=${expected_code}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/mode-${name}.${output}
      ${_magic}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(mode-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_text_export_test(markdown-pdf texts/markdown.md pdf 0)
add_text_export_test(markdown-export-reject texts/markdown.md png 1)
add_text_export_test(text-export-reject texts/blink.cpp pdf 1)
# a diagram far larger than any image buffer still exports: the raster is scaled to
# fit the bounds (RENDER_MAX_RASTER_*), the png is produced, never a failed allocation
add_test(NAME render-huge-scene
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/huge-scene.graphml
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/render-huge-scene.png
    -DPNG_MAGIC=1
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(render-huge-scene PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${L0_ENVIRONMENT}")
add_text_test(new-text diagrams/hierarchy.graphml 0)
add_mode_test(compare-saved geometry 0)
add_mode_test(compare-refresh geometry 0)
add_mode_test(compare-reject geometry 4)
add_mode_test(diff-reject geometry 4)
add_tabs_test(close-discard hierarchy 0)
add_tabs_test(close-refused hierarchy 4)
add_tabs_test(save-untitled hierarchy 4)
add_tabs_test(save-diff hierarchy 4)

# The polygon is an optional exploratory framework with its own runner
# (tests/polygon/run-polygon.sh, python -m polygon). It needs Python 3.11+
# (tomllib) and a configured backend, so it is NOT part of the default test
# run; enable its ctest tier with -DPOLYGON_TESTS=ON (see docs/POLYGON.md).
option(POLYGON_TESTS "register the polygon unit tests and regression cases in ctest" OFF)
if(POLYGON_TESTS)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME polygon-unit
      COMMAND ${Python3_EXECUTABLE} -m unittest discover -s tests -t .
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/polygon)
    set_tests_properties(polygon-unit PROPERTIES
      TIMEOUT 300
      ENVIRONMENT "${L0_ENVIRONMENT};POLYGON_INSPECTOR=$<TARGET_FILE:CyberiadaPro>")

    # The polygon regression tier: one case per open problem of the register,
    # green while the recorded failure reproduces (see docs/POLYGON.md)
    function(add_polygon_case id)
      add_test(NAME polygon-${id}
        COMMAND ${Python3_EXECUTABLE} -m polygon check --problem ${id}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/polygon)
      set_tests_properties(polygon-${id} PROPERTIES
        TIMEOUT 120
        ENVIRONMENT "${L0_ENVIRONMENT};POLYGON_INSPECTOR=$<TARGET_FILE:CyberiadaPro>")
    endfunction()
    include(${CMAKE_CURRENT_SOURCE_DIR}/polygon/problems/cases.cmake OPTIONAL)
  endif()
endif()

# The L2 editing test suite: run the edit script, then compare both the dump
# and the saved document with the good files, and re-open the saved document
# (see docs/TESTING.md)
function(add_l2_test case diagram)
  add_test(NAME l2-${case}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/${case}.script
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/l2-${case}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${case}-output.txt
      -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/l2-${case}.graphml
      -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${case}-output.graphml
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l2-${case} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(l2-${case} "${CMAKE_CURRENT_SOURCE_DIR}/good/${case}-output.txt" FALSE)
endfunction()

add_l2_test(add-elements hierarchy)
add_l2_test(add-transition geometry)
add_l2_test(repaint comment-transition)
add_l2_test(rename-move geometry)
add_l2_test(drop-push empty)
add_l2_test(reparent hierarchy)
add_l2_test(delete geometry)
add_l2_test(actions empty-actions)
add_l2_test(transition-action lift)
add_l2_test(comments hierarchy)
add_l2_test(nested-comment-link geometry)
add_l2_test(vertices choice)
add_l2_test(history empty)
add_l2_test(submachine empty)
add_l2_test(update-meta meta)
add_l2_test(update-id geometry)
add_l2_test(subjects hierarchy)
add_l2_test(transition-subjects comment-transition)
add_l2_test(subject-draw comment-transition)
add_l2_test(subject-verbs comment-transition)
add_l2_test(subject-reconstruct comment-transition)
add_l2_test(subject-choice comment-transition)
add_l2_test(subject-delete comment-transition)
add_l2_test(subject-handles comment-transition)
add_l2_test(gestures geometry)
add_l2_test(transition-notation geometry)
add_l2_test(edge-points polyline)
add_l2_test(loop-endpoint-centre polyline)
add_l2_test(copy-paste empty)
add_l2_test(set-color empty)
add_l2_test(collapse collapsed)
add_l2_test(reconstruct-two-sms two-sms)
add_l2_test(update-geometry partial-geometry)
add_l2_test(center geometry)
add_l2_test(snap-transition polyline)
add_l2_test(snap-alt polyline)

# a batch run starts with snap off whatever the settings hold (EDIT-TOOL-14):
# under a profile with snap on, the snap-transition gestures give the snap-alt
# result, so the case owns no reference file. The settings file is named after
# CYBERIADA_VENDOR/CYBERIADA_APP_NAME (the root CMakeLists.txt)
set(SNAP_CONFIG_HOME ${CMAKE_CURRENT_BINARY_DIR}/config-snap)
file(WRITE "${SNAP_CONFIG_HOME}/${CYBERIADA_VENDOR}/${CYBERIADA_APP_NAME}.ini"
  "[display]\nsnapMode=true\ngridSpacing=20\n")
set(SNAP_ENVIRONMENT ${L0_ENVIRONMENT})
list(FILTER SNAP_ENVIRONMENT EXCLUDE REGEX "^(XDG_CONFIG_HOME|CYBERIADA_PRO_CONFIG_HOME)=")
list(APPEND SNAP_ENVIRONMENT "XDG_CONFIG_HOME=${SNAP_CONFIG_HOME}"
  "CYBERIADA_PRO_CONFIG_HOME=${SNAP_CONFIG_HOME}")
add_test(NAME l2-snap-default
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/polyline.graphml
    -DSCRIPT=scripts/snap-default.script
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/l2-snap-default.out
    -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/snap-alt-output.txt
    -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/l2-snap-default.graphml
    -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/snap-alt-output.graphml
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(l2-snap-default PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${SNAP_ENVIRONMENT}")
_cyb_mark_render(l2-snap-default "${CMAKE_CURRENT_SOURCE_DIR}/good/snap-alt-output.txt" FALSE)

# The L2 text cases run with the text shown: the canvas text verbs need the
# text items on the canvas (see docs/TESTING.md)
function(add_l2_text_test case diagram)
  add_test(NAME l2-${case}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/${case}.script
      -DTEXT=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/l2-${case}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${case}-output.txt
      -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/l2-${case}.graphml
      -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${case}-output.graphml
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l2-${case} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(l2-${case} "${CMAKE_CURRENT_SOURCE_DIR}/good/${case}-output.txt" TRUE)
endfunction()

add_l2_text_test(text-edit geometry)
add_l2_text_test(double-click geometry)
add_l2_text_test(subject-fragment comment-transition)
add_l2_text_test(comment-selection comment-transition)
add_l2_text_test(render-markdown markdown-render-comments)
add_l2_text_test(auto-type comment-transition)

# a comment subject link survives an undo rebuild and a later transition redraw
# without leaving a freed item in the scene for the next paint (polygon P-22):
# the orphan audit walks and paints every item, so a dangling one crashes here
add_test(NAME l2-loop-redraw-audit
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/polyline.graphml
    -DSCRIPT=scripts/loop-redraw-audit.script
    -DTEXT=1
    -DDUMP_AUDIT=1
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/l2-loop-redraw-audit.out
    -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/loop-redraw-audit-output.txt
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(l2-loop-redraw-audit PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${L0_ENVIRONMENT}")
_cyb_mark_render(l2-loop-redraw-audit "${CMAKE_CURRENT_SOURCE_DIR}/good/loop-redraw-audit-output.txt" TRUE)

# a setting verb with a wrong argument is a script error (EDIT-TEXT-14)
add_test(NAME l2-render-markdown-reject
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/markdown-render-comments.graphml
    -DSCRIPT=scripts/render-markdown-reject.script
    -DEXPECTED=4
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(l2-render-markdown-reject PROPERTIES
  TIMEOUT 60
  ENVIRONMENT "${L0_ENVIRONMENT}")

# The undo test suite: a script edits and undoes (or redoes) through the
# batch verbs, and the dump must equal an EXISTING good file - the untouched
# diagram's L1 dump after the undo, the edited L2 dump after the redo - so the
# cases own no reference file (see docs/TESTING.md)
function(add_undo_test case diagram good)
  set(_save)
  if(ARGC GREATER 3)
    set(_save
      -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/undo-${case}.graphml
      -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${ARGV3}-output.graphml)
  endif()
  add_test(NAME undo-${case}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/${case}.script
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/undo-${case}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${good}-output.txt
      ${_save}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(undo-${case} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_undo_test(undo-all hierarchy hierarchy)
add_undo_test(redo-all hierarchy add-elements add-elements)
add_undo_test(gestures-undo geometry geometry)
add_undo_test(center-undo geometry geometry)

# The reconstruction test suite: the document is loaded with the library's
# geometry reconstruction, then the scene dump and the saved document are
# compared with the good files; the -sm cases create the state machine border
# as well (see docs/TESTING.md)
function(add_reconstruct_test name)
  set(_sm)
  set(_suffix reconstruct)
  if(ARGC GREATER 1 AND ARGV1 STREQUAL "SM")
    set(_sm -DRECONSTRUCT_SM=1)
    set(_suffix reconstruct-sm)
  endif()
  add_test(NAME ${_suffix}-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${name}.graphml
      -DRECONSTRUCT=1 ${_sm}
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${_suffix}-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-${_suffix}-output.txt
      -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/${_suffix}-${name}.graphml
      -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-${_suffix}-output.graphml
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(${_suffix}-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_reconstruct_test(hierarchy)
add_reconstruct_test(hierarchy SM)
add_reconstruct_test(broken-point-comment)
add_reconstruct_test(geometry)

# The inspection test suite: the read-only mode draws the document geometry -
# the region rectangles and the coordinate origins - so the render differs
# from the editing one; an edit script must be refused (see docs/TESTING.md)
function(add_inspect_render_test name)
  add_test(NAME inspect-render-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${name}.graphml
      -DINSPECT=1
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/inspect-render-${name}.png
      -DIMAGE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-inspect-render.png
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(inspect-render-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(inspect-render-${name} "${CMAKE_CURRENT_SOURCE_DIR}/good/${name}-inspect-render.png" FALSE)
endfunction()

add_inspect_render_test(geometry)
add_inspect_render_test(cyb-geometry)

# a refused mutation is a script error
function(add_inspect_reject_test case diagram)
  add_test(NAME inspect-reject-${case}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSCRIPT=scripts/${case}.script
      -DINSPECT=1
      -DEXPECTED=4
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(inspect-reject-${case} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_inspect_reject_test(add-elements hierarchy)
add_inspect_reject_test(delete geometry)
add_inspect_reject_test(rename-move geometry)
add_inspect_reject_test(update-meta meta)
add_inspect_reject_test(vertices choice)

# The save format suite: the document is written in the chosen format and must
# re-open cleanly (see docs/TESTING.md)
function(add_save_format_test diagram format)
  add_test(NAME save-${format}-${diagram}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSAVE_FORMAT=${format}
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/save-${format}-${diagram}.graphml
      -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${diagram}-${format}-output.graphml
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(save-${format}-${diagram} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_save_format_test(geometry yed-ostranna)
add_save_format_test(geometry yed-berloga)
# the Lapki IDE dialect for lapki-client and lapki-compiler
add_save_format_test(meta lapki)

# the yEd formats keep a single state machine only
function(add_save_reject_test diagram format)
  add_test(NAME save-reject-${format}-${diagram}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DSAVE_FORMAT=${format}
      -DEXPECTED=3
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/save-reject-${format}-${diagram}.graphml
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(save-reject-${format}-${diagram} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_save_reject_test(two-sms yed-ostranna)
# the Lapki format needs the platform name
add_save_reject_test(geometry lapki)

# The L3 render test suite: the exported scene image must match the good
# image within the comparison tolerance (see docs/TESTING.md)
function(add_l3_test diagram)
  add_test(NAME l3-${diagram}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/l3-${diagram}.png
      -DIMAGE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${diagram}-render.png
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l3-${diagram} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(l3-${diagram} "${CMAKE_CURRENT_SOURCE_DIR}/good/${diagram}-render.png" FALSE)
endfunction()

# The vector export suite: the svg is compared byte by byte, as the saved
# documents are; the pdf embeds a creation date, so its shape is checked
# (see docs/TESTING.md)
function(add_l3_svg_test diagram)
  add_test(NAME l3-svg-${diagram}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/l3-${diagram}.svg
      -DSVG_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/${diagram}-render.svg
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l3-svg-${diagram} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
  _cyb_mark_render(l3-svg-${diagram} "${CMAKE_CURRENT_SOURCE_DIR}/good/${diagram}-render.svg" FALSE)
endfunction()

function(add_l3_pdf_test diagram)
  add_test(NAME l3-pdf-${diagram}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=diagrams/${diagram}.graphml
      -DEXPECTED=0
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/l3-${diagram}.pdf
      -DPDF_MAGIC=1
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(l3-pdf-${diagram} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

# the SVG export recording its source (EDIT-IO-8): the diagram copied into a fresh work dir,
# so the source is named beside the image; the refusals of a modified diagram and of a PNG
set(_svg_work ${CMAKE_CURRENT_BINARY_DIR}/export-svg-metadata)
add_test(NAME export-svg-metadata
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DCLEAN_DIR=${_svg_work}
    "-DSEED=${CMAKE_CURRENT_SOURCE_DIR}/diagrams/geometry.graphml>${_svg_work}/geometry.graphml"
    -DINPUT=${_svg_work}/geometry.graphml
    -DIMAGE_OUT=${_svg_work}/geometry.svg
    -DSVG_METADATA=1
    "-DIMAGE_CONTAINS=<title>test-geometry-1</title>|<desc>Generated by CyberiadaPro from geometry.graphml</desc>|<dc:source>geometry.graphml</dc:source>|<dc:format>image/svg+xml</dc:format>|<cyb:sourceDigest>sha256:|xmlns:cyb=\"https://cyberiada.dev/ns/svg#\""
    -DEXPECTED=0
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
add_test(NAME export-svg-metadata-modified-reject
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/geometry.graphml
    -DSCRIPT=scripts/export-svg-metadata-modified-reject.script
    -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/export-svg-metadata-modified.svg
    -DSVG_METADATA=1
    -DEXPECTED=1
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
add_test(NAME export-svg-metadata-png-reject
  COMMAND ${CMAKE_COMMAND}
    -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
    -DINPUT=diagrams/geometry.graphml
    -DIMAGE_OUT=${CMAKE_CURRENT_BINARY_DIR}/export-svg-metadata.png
    -DSVG_METADATA=1
    -DEXPECTED=1
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
set_tests_properties(export-svg-metadata export-svg-metadata-modified-reject export-svg-metadata-png-reject
  PROPERTIES TIMEOUT 60 ENVIRONMENT "${L0_ENVIRONMENT}")

add_l3_svg_test(geometry)
add_l3_svg_test(choice)
add_l3_pdf_test(geometry)

add_l3_test(empty-actions)
add_l3_test(cyb-geometry)
add_l3_test(geometry)
add_l3_test(sources)
add_l3_test(choice)
add_l3_test(polyline)
add_l3_test(comment-transition)

# The L4 in-process test suite: QtTest classes linked against the core library,
# checking the model contract and the scene structure directly. They share one
# runner binary (l4) dispatched by the test name (l4_main.cpp / l4_runner.h), so
# the core is linked once rather than once per test (see docs/TESTING.md).
add_executable(l4
  l4/l4_main.cpp
  l4/l4-arch.cpp
  l4/l4-assistant-core.cpp
  l4/l4-assistant.cpp
  l4/l4-assistant-edits.cpp
  l4/l4-autoreplace.cpp
  l4/l4-calibration.cpp
  l4/l4-checks.cpp
  l4/l4-collapse.cpp
  l4/l4-colors.cpp
  l4/l4-data-edit.cpp
  l4/l4-data-table.cpp
  l4/l4-data-update.cpp
  l4/l4-data.cpp
  l4/l4-dialog.cpp
  l4/l4-disk.cpp
  l4/l4-elements.cpp
  l4/l4-find.cpp
  l4/l4-git.cpp
  l4/l4-highlight.cpp
  l4/l4-implicit.cpp
  l4/l4-indent.cpp
  l4/l4-interface.cpp
  l4/l4-json.cpp
  l4/l4-keys.cpp
  l4/l4-language.cpp
  l4/l4-links.cpp
  l4/l4-log.cpp
  l4/l4-markdown-formula.cpp
  l4/l4-markdown-outline.cpp
  l4/l4-markdown-tools.cpp
  l4/l4-markdown.cpp
  l4/l4-model.cpp
  l4/l4-modes.cpp
  l4/l4-platforms.cpp
  l4/l4-plugin-core.cpp
  l4/l4-plugin-modes.cpp
  l4/l4-plugins.cpp
  l4/l4-project.cpp
  l4/l4-properties.cpp
  l4/l4-quantities.cpp
  l4/l4-record.cpp
  l4/l4-records.cpp
  l4/l4-repository.cpp
  l4/l4-scene.cpp
  l4/l4-sync.cpp
  l4/l4-tabs.cpp
  l4/l4-text-fill.cpp
  l4/l4-text.cpp
  l4/l4-textdiff.cpp
  l4/l4-translation.cpp
  l4/l4-window.cpp)
target_link_libraries(l4 CyberiadaEditorCore Qt5::Test)
target_include_directories(l4 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/l4)

function(add_l4_test name)
  add_test(NAME l4-${name} COMMAND l4 ${name})
  set_tests_properties(l4-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}"
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endfunction()

add_l4_test(model)
add_l4_test(scene)
add_l4_test(links)
add_l4_test(collapse)
add_l4_test(dialog)
add_l4_test(text)
add_l4_test(properties)
add_l4_test(highlight)
add_l4_test(window)
add_l4_test(log)
add_l4_test(tabs)
add_l4_test(language)
add_l4_test(translation)
add_l4_test(modes)
add_l4_test(markdown)
add_l4_test(find)
add_l4_test(disk)
add_l4_test(git)
add_l4_test(repository)
add_l4_test(keys)
add_l4_test(autoreplace)
add_l4_test(textdiff)
add_l4_test(colors)
add_l4_test(json)
add_l4_test(data)
add_l4_test(data-edit)
add_l4_test(data-table)
add_l4_test(data-update)
add_l4_test(quantities)
add_l4_test(calibration)
add_l4_test(markdown-tools)
add_l4_test(markdown-outline)
add_l4_test(text-fill)
add_l4_test(indent)
add_l4_test(markdown-formula)
add_l4_test(elements)
add_l4_test(platforms)
add_l4_test(checks)
add_l4_test(sync)
add_l4_test(implicit)
add_l4_test(interface)
add_l4_test(arch)
add_l4_test(project)
add_l4_test(assistant-core)
add_l4_test(assistant)
add_l4_test(assistant-edits)

# the dialog with a model (docs/ASSISTANT.md): the answers come from a file, no server is needed
function(add_assistant_test name input expected_code)
  cmake_parse_arguments(A "NO_PROFILE;SERVER_LOG" "PROFILE;PLUGINS" "" ${ARGN})
  if(NOT A_PROFILE)
    set(A_PROFILE profile)
  endif()
  set(_options -DDUMP_ASSISTANT=1)
  if(A_SERVER_LOG)
    set(_options -DDUMP_SERVER_LOG=1)
  endif()
  if(NOT A_NO_PROFILE)
    list(APPEND _options -DLLM_PROFILE=assistant/${A_PROFILE}.json)
  endif()
  if(A_PLUGINS)
    list(APPEND _options -DPLUGIN_PATH=${CMAKE_CURRENT_BINARY_DIR}/plugins/${A_PLUGINS})
  endif()
  # the log holds the whole instructions: its content is checked by l4-assistant-core
  if(expected_code EQUAL 0 AND NOT A_SERVER_LOG)
    list(APPEND _options -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/assistant-${name}.out
                         -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/assistant-${name}-output.txt)
  endif()
  add_test(NAME assistant-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${input}
      -DSCRIPT=scripts/assistant-${name}.script
      -DNO_DUMP=1
      -DEXPECTED=${expected_code}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      ${_options}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(assistant-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_assistant_test(ask diagrams/lift.graphml 0)
add_assistant_test(files diagrams/lift.graphml 0)
add_assistant_test(selection diagrams/geometry.graphml 0)
add_assistant_test(summary diagrams/lift.graphml 0)
add_assistant_test(log diagrams/lift.graphml 0 SERVER_LOG)
add_assistant_test(review diagrams/lift.graphml 0 PROFILE edits-profile)
add_assistant_test(direct diagrams/lift.graphml 0 PROFILE edits-profile)
add_assistant_test(mode-ask diagrams/lift.graphml 0 PROFILE edits-profile)
add_assistant_test(draft diagrams/lift.graphml 0 PROFILE draft-profile)
add_assistant_test(project projects/box/box.graphml 0 PROFILE project-profile)
add_assistant_test(plugins diagrams/lift.graphml 0 PROFILE plugins-profile PLUGINS tools)
add_assistant_test(cards diagrams/lift.graphml 0 PROFILE cards-profile PLUGINS cards)
add_assistant_test(no-proposal diagrams/lift.graphml 4)
add_assistant_test(no-profile diagrams/lift.graphml 4 NO_PROFILE)
add_assistant_test(no-file diagrams/lift.graphml 4)

# The MCP server: the lines of mcp/<name>.txt go to stdin, the messages are compared with the good
# file; the edits change a copy of the input, compared with its own good one
function(add_mcp_test name input)
  cmake_parse_arguments(M "EDITS" "EXPECTED" "" ${ARGN})
  add_test(NAME mcp-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/${input}
      -DMESSAGES=${CMAKE_CURRENT_SOURCE_DIR}/mcp/${name}.txt
      -DGOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/mcp-${name}
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/mcp-work/${name}
      -DEDITS=${M_EDITS}
      -DEXPECTED=${M_EXPECTED}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunMcpTest.cmake)
  set_tests_properties(mcp-${name} PROPERTIES TIMEOUT 60 ENVIRONMENT "${L0_ENVIRONMENT}")
endfunction()

add_mcp_test(modern diagrams/lift.graphml)
add_mcp_test(legacy diagrams/lift.graphml)
add_mcp_test(edits diagrams/lift.graphml EDITS)
add_mcp_test(project projects/box)
add_mcp_test(no-file diagrams/none.graphml EXPECTED 1)

# The plugin layer: the batch plugin stage over the example plugins of
# plugins/<set>/, which all run one helper with no dependencies (see
# docs/TESTING.md, Plugins)
set(PLUGIN_TEST_DIR ${CMAKE_CURRENT_BINARY_DIR}/plugins)
add_executable(plugin-helper plugin-helper/plugin_helper.cpp)
set_target_properties(plugin-helper PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PLUGIN_TEST_DIR}/bin)
foreach(_config ${CMAKE_CONFIGURATION_TYPES})
  string(TOUPPER ${_config} _config)
  set_target_properties(plugin-helper PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${_config} ${PLUGIN_TEST_DIR}/bin)
endforeach()
# the descriptors call ${plugin_dir}/../../bin/plugin-helper: the sets sit next to it
file(GLOB_RECURSE _plugin_files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/plugins
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/*)
# a reused build keeps no fixture renamed or removed in the sources: it would join its set
file(GLOB _plugin_copies ${PLUGIN_TEST_DIR}/*)
list(REMOVE_ITEM _plugin_copies ${PLUGIN_TEST_DIR}/bin)
if(_plugin_copies)
  file(REMOVE_RECURSE ${_plugin_copies})
endif()
foreach(_file ${_plugin_files})
  configure_file(plugins/${_file} ${PLUGIN_TEST_DIR}/${_file} COPYONLY)
endforeach()
# a settings profile naming the interpreter of the interp plugin (EDIT-PLUG-4)
set(PLUGIN_CONFIG_DIR ${CMAKE_CURRENT_BINARY_DIR}/config-plugins)
file(WRITE "${PLUGIN_CONFIG_DIR}/${CYBERIADA_VENDOR}/${CYBERIADA_APP_NAME}.ini"
  "[plugin-interpreters]\ncyb-test-helper=${PLUGIN_TEST_DIR}/bin/plugin-helper${CMAKE_EXECUTABLE_SUFFIX}\n")
# a user plugin folder for the default search path (EDIT-PLUG-1)
set(PLUGIN_USER_DATA ${CMAKE_CURRENT_BINARY_DIR}/data-user)
configure_file(plugins/main/echo/plugin.json
  "${PLUGIN_USER_DATA}/${CYBERIADA_VENDOR}/${CYBERIADA_APP_NAME}/plugins/echo/plugin.json" COPYONLY)

# add_plugin_test(<case> [INPUT f] [PLUGIN id[:action]] [PARAMS p...] [PATHS set...]
#   [SCRIPT f] [SESSION f] [EXPECTED n] [FORBID text] [SEED src>dst] [CONFIG dir] [DATA dir]
#   [ENV var=value...] [DUMP] [DUMP_PLUGIN] [DUMP_SESSION] [DUMP_STACK] [DUMP_TABS] [DUMP_ACTIONS]
#   [LIST] [NO_DUMP] [SAVE] [INSPECT] [CLEAN] [NOPATH])
# compares good/plugin-<case>-output.txt when a section is dumped and
# good/plugin-<case>-output.graphml with SAVE; the work dir is plugin-work/<case>
function(add_plugin_test name)
  cmake_parse_arguments(P "DUMP;DUMP_PLUGIN;DUMP_SESSION;DUMP_STACK;DUMP_TABS;DUMP_ACTIONS;LIST;NO_DUMP;SAVE;INSPECT;CLEAN;NOPATH"
    "INPUT;PLUGIN;SCRIPT;SESSION;EXPECTED;FORBID;SEED;CONFIG;DATA;LLM_PROFILE;EDITS" "PARAMS;PATHS;ENV;MARKERS;CONTEXT" ${ARGN})
  if(NOT DEFINED P_EXPECTED)
    set(P_EXPECTED 0)
  endif()
  if(NOT P_PATHS)
    set(P_PATHS main)
  endif()
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/plugin-work/${name})
  set(_vars -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro> -DEXPECTED=${P_EXPECTED}
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR})
  if(NOT P_NOPATH)
    set(_paths)
    foreach(_set ${P_PATHS})
      list(APPEND _paths ${PLUGIN_TEST_DIR}/${_set})
    endforeach()
    string(REPLACE ";" "|" _paths "${_paths}")
    list(APPEND _vars "-DPLUGIN_PATH=${_paths}")
  endif()
  if(P_PARAMS)
    string(REPLACE ";" "|" _params "${P_PARAMS}")
    list(APPEND _vars "-DPLUGIN_PARAMS=${_params}")
  endif()
  string(REPLACE "<work>" "${_work}" P_INPUT "${P_INPUT}")
  string(REPLACE "<work>" "${_work}" _vars "${_vars}")
  if(P_CONTEXT)
    string(REPLACE ";" "|" _context "${P_CONTEXT}")
    list(APPEND _vars "-DPLUGIN_CONTEXT=${_context}")
  endif()
  foreach(_option INPUT PLUGIN SCRIPT FORBID LLM_PROFILE EDITS)
    if(P_${_option})
      list(APPEND _vars "-D${_option}=${P_${_option}}")
    endif()
  endforeach()
  if(P_SESSION)
    list(APPEND _vars "-DSESSION_SCRIPT=${P_SESSION}")
  endif()
  foreach(_flag DUMP_PLUGIN DUMP_SESSION DUMP_STACK DUMP_TABS DUMP_ACTIONS INSPECT NO_DUMP)
    if(P_${_flag})
      list(APPEND _vars -D${_flag}=1)
    endif()
  endforeach()
  if(P_LIST)
    list(APPEND _vars -DLIST_PLUGINS=1)
  endif()
  if(P_CLEAN OR P_SEED OR P_MARKERS)
    list(APPEND _vars -DCLEAN_DIR=${_work})
  endif()
  # the directories made in the work dir before the run: a .git cannot be committed
  if(P_MARKERS)
    set(_markers)
    foreach(_marker ${P_MARKERS})
      list(APPEND _markers ${_work}/${_marker})
    endforeach()
    string(REPLACE ";" "|" _markers "${_markers}")
    list(APPEND _vars "-DMARKERS=${_markers}")
  endif()
  if(P_SEED)
    string(REPLACE ">" ";" _seed "${P_SEED}")
    list(GET _seed 0 _src)
    list(GET _seed 1 _dst)
    if(NOT IS_ABSOLUTE "${_src}")
      set(_src ${CMAKE_CURRENT_SOURCE_DIR}/${_src})
    endif()
    list(APPEND _vars "-DSEED=${_src}>${_work}/${_dst}")
  endif()
  if(P_DUMP OR P_DUMP_PLUGIN OR P_DUMP_SESSION OR P_DUMP_STACK OR P_DUMP_TABS OR P_DUMP_ACTIONS OR P_LIST OR
     P_NO_DUMP)
    list(APPEND _vars -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/plugin-${name}.out
      -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/plugin-${name}-output.txt)
  endif()
  if(P_SAVE)
    list(APPEND _vars -DSAVE_OUT=${CMAKE_CURRENT_BINARY_DIR}/plugin-${name}.graphml
      -DSAVE_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/plugin-${name}-output.graphml)
  endif()
  add_test(NAME plugin-${name}
    COMMAND ${CMAKE_COMMAND} ${_vars} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  # hermetic: only --plugin-path folders unless the case sets the variable itself
  set(_env)
  foreach(_entry ${L0_ENVIRONMENT})
    if(P_CONFIG AND _entry MATCHES "^(XDG_CONFIG_HOME|CYBERIADA_PRO_CONFIG_HOME)=")
      string(REGEX REPLACE "=.*" "=${P_CONFIG}" _entry "${_entry}")
    endif()
    # the case sets the data home and the plugin path below
    if(NOT _entry MATCHES "^(XDG_DATA_HOME|CYBERIADA_PRO_DATA_HOME|CYBERIADA_PRO_PLUGIN_PATH)=")
      list(APPEND _env "${_entry}")
    endif()
  endforeach()
  if(P_DATA)
    list(APPEND _env "XDG_DATA_HOME=${P_DATA}" "CYBERIADA_PRO_DATA_HOME=${P_DATA}")
  else()
    list(APPEND _env "XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/data"
      "CYBERIADA_PRO_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/data")
  endif()
  set(_has_path OFF)
  foreach(_entry ${P_ENV})
    if(_entry MATCHES "^CYBERIADA_PRO_PLUGIN_PATH=")
      set(_has_path ON)
    endif()
  endforeach()
  if(NOT _has_path)
    list(APPEND _env "CYBERIADA_PRO_PLUGIN_PATH=")
  endif()
  list(APPEND _env ${P_ENV})
  set_tests_properties(plugin-${name} PROPERTIES TIMEOUT 60 ENVIRONMENT "${_env}")
endfunction()

# the recordings (EDIT-DATA-3..8): a fake platform plugin of plugins/records/ answers the sessions from
# a script of projects/records/, in a repository of its own (add_git_test), at a fixed time; DUMP_RECORD
# prints the record, the bytes of its file are checked by l4-record
function(add_record_test name)
  if(NOT EDITOR_TEST_GIT)
    return()
  endif()
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/record-${name})
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0 -DDUMP_TABS=1 -DDUMP_RECORD=1
                -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/record-${name}.out
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/record-${name}-output.txt)
  endif()
  add_test(NAME record-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DGIT=${GIT_EXECUTABLE}
      -DCLEAN_DIR=${_work}
      -DGIT_SETUP=${CMAKE_CURRENT_SOURCE_DIR}/scripts/record-${name}.setup
      -DTESTS_DIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DINPUT=CYBERIADA.md
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/record-${name}.script
      -DPLUGIN_PATH=${PLUGIN_TEST_DIR}/records
      -DNO_DUMP=1
      -DWORKDIR=${_work}
      ${_result}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(record-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT};TZ=UTC0;CYBERIADA_RECORD_TIME=1767225600")
endfunction()

add_record_test(run)
add_record_test(store)
add_record_test(import)
add_record_test(import-told)
add_record_test(import-unknown)
add_record_test(changed)
add_record_test(uncommitted-reject)
add_record_test(edited-reject)
add_record_test(store-reject)
add_record_test(silent-reject)
add_record_test(scenario-reject)
add_record_test(missing-reject)
add_record_test(again-reject)
add_record_test(build-reject)
add_record_test(save-reject)
add_record_test(argument-reject)
add_record_test(git-reject)

# the Records tab (EDIT-DATA-7/8) of projects/plots/: the list, what the plot draws; a reject exits with 4
function(add_records_test name)
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4)
  else()
    set(_result -DEXPECTED=0 -DDUMP_TABS=1 -DDUMP_RECORD=1
                -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/records-${name}.out
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/records-${name}-output.txt)
  endif()
  add_test(NAME records-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DINPUT=projects/plots/CYBERIADA.md
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/records-${name}.script
      -DNO_DUMP=1
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      ${_result}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(records-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT};TZ=UTC0")
endfunction()

add_records_test(list)
add_records_test(lines)
add_records_test(points)
add_records_test(histogram)
add_records_test(column)
add_records_test(store)
add_records_test(again)
add_records_test(unknown-reject)
add_records_test(axis-reject)
add_records_test(version-reject)
add_records_test(draw-reject)
add_records_test(tab-reject)
add_records_test(save-reject)
add_records_test(mode-reject)
add_records_test(argument-reject)

# the calibration (EDIT-DATA-18, 19): a copy of projects/calibration/, which Apply writes into, at a
# fixed time; the laws and the calibration, then the table
function(add_calibrate_test name)
  set(_work ${CMAKE_CURRENT_BINARY_DIR}/calibrate-${name})
  set(_seeds)
  file(GLOB_RECURSE _files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/projects/calibration
    ${CMAKE_CURRENT_SOURCE_DIR}/projects/calibration/*)
  foreach(_file ${_files})
    list(APPEND _seeds "${CMAKE_CURRENT_SOURCE_DIR}/projects/calibration/${_file}>${_work}/${_file}")
  endforeach()
  string(REPLACE ";" "|" _seeds "${_seeds}")
  if(name MATCHES "reject$")
    set(_result -DEXPECTED=4 -DNO_DUMP=1)
  else()
    set(_result -DEXPECTED=0 -DDUMP_TABS=1 -DDUMP_CALIBRATION=1
                -DDUMP_GOOD=${CMAKE_CURRENT_SOURCE_DIR}/good/calibrate-${name}-output.txt)
  endif()
  add_test(NAME calibrate-${name}
    COMMAND ${CMAKE_COMMAND}
      -DBATCH_BIN=$<TARGET_FILE:CyberiadaPro>
      -DCLEAN_DIR=${_work}
      "-DSEED=${_seeds}"
      -DINPUT=CYBERIADA.md
      -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/calibrate-${name}.script
      -DWORKDIR=${_work}
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/calibrate-${name}.out
      ${_result}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RunBatchTest.cmake)
  set_tests_properties(calibrate-${name} PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "${L0_ENVIRONMENT};TZ=UTC0;CYBERIADA_RECORD_TIME=1767225600")
endfunction()

add_calibrate_test(line)
add_calibrate_test(known)
add_calibrate_test(again)
add_calibrate_test(law-reject)
add_calibrate_test(unusable-reject)
add_calibrate_test(linear-reject)
add_calibrate_test(find-reject)
add_calibrate_test(few-reject)
add_calibrate_test(same-reject)
add_calibrate_test(rows-reject)
add_calibrate_test(record-reject)
add_calibrate_test(number-reject)
add_calibrate_test(argument-reject)

# discovery (EDIT-PLUG-1..4)
add_plugin_test(list-main LIST)
add_plugin_test(list-rejected LIST PATHS rejected)
add_plugin_test(list-shadow LIST PATHS shadow main)
add_plugin_test(list-env-user LIST NOPATH DATA ${PLUGIN_USER_DATA}
  ENV "CYBERIADA_PRO_PLUGIN_PATH=${PLUGIN_TEST_DIR}/shadow")
add_plugin_test(list-prefs LIST CONFIG ${PLUGIN_CONFIG_DIR})
# a fresh profile holding only the pre-release store gives the same list (EDIT-UI-5)
set(LEGACY_SETTINGS ${CMAKE_CURRENT_BINARY_DIR}/legacy-settings.ini)
file(WRITE ${LEGACY_SETTINGS}
  "[plugin-interpreters]\ncyb-test-helper=${PLUGIN_TEST_DIR}/bin/plugin-helper${CMAKE_EXECUTABLE_SUFFIX}\n")
add_plugin_test(list-prefs-adopted LIST
  SEED "${LEGACY_SETTINGS}>config/${CYBERIADA_VENDOR}/${CYBERIADA_LEGACY_APP_NAME}.ini"
  CONFIG ${CMAKE_CURRENT_BINARY_DIR}/plugin-work/list-prefs-adopted/config)
# the run, stdout and the variables (EDIT-PLUG-8/9, EDIT-PLUG-27/28)
add_plugin_test(log INPUT diagrams/hierarchy.graphml PLUGIN echo DUMP_PLUGIN)
# a plugin of platforms: the constants of the data written into the program first (EDIT-PROJ-19)
add_plugin_test(constants-written INPUT projects/names/meter.graphml PLUGIN builder:build PATHS builder DUMP_PLUGIN)
add_plugin_test(log-empty PLUGIN echo DUMP_PLUGIN)
add_plugin_test(log-stdout INPUT diagrams/hierarchy.graphml PLUGIN echo NO_DUMP)
add_plugin_test(vars INPUT diagrams/geometry.graphml SCRIPT scripts/plugin-select.script
  PLUGIN vars:all DUMP_PLUGIN)
add_plugin_test(vars-params INPUT diagrams/hierarchy.graphml PLUGIN vars:all DUMP_PLUGIN
  PARAMS flag=true count=7 mode=slow name=abc)
add_plugin_test(vars-untitled PLUGIN vars:all DUMP_PLUGIN)
add_plugin_test(meta INPUT diagrams/meta.graphml PLUGIN vars:meta DUMP_PLUGIN)
add_plugin_test(unknown-var INPUT diagrams/hierarchy.graphml PLUGIN vars:unknown-var
  DUMP_PLUGIN EXPECTED 6)
# the language reaches the plugin, en in the batch mode (EDIT-PLUG-33)
add_plugin_test(language INPUT diagrams/hierarchy.graphml PLUGIN vars:language DUMP_PLUGIN)
# the declared metainformation fills an absent key before the run (EDIT-PLUG-34)
add_plugin_test(meta-set INPUT diagrams/hierarchy.graphml PLUGIN vars:fill DUMP_PLUGIN DUMP_STACK SAVE)
add_plugin_test(meta-kept INPUT diagrams/code-highlight.graphml PLUGIN vars:fill DUMP_PLUGIN DUMP_STACK)
add_plugin_test(meta-same INPUT diagrams/markdown-comments.graphml PLUGIN vars:fill DUMP_PLUGIN DUMP_STACK)
add_plugin_test(meta-empty PLUGIN vars:fill DUMP_PLUGIN DUMP_STACK)
add_plugin_test(meta-inspect INPUT diagrams/hierarchy.graphml PLUGIN vars:fill DUMP_PLUGIN INSPECT)
# request.json, the parameter files and the secrets (EDIT-PLUG-9/10)
add_plugin_test(request INPUT diagrams/hierarchy.graphml PLUGIN request DUMP_PLUGIN
  PARAMS prompt=@plugins/data/prompt.md key=env:PLUGIN_TEST_SECRET
  ENV PLUGIN_TEST_SECRET=s3cr3t FORBID s3cr3t)
add_plugin_test(secret-file INPUT diagrams/hierarchy.graphml PLUGIN request DUMP_PLUGIN
  PARAMS prompt=@@literal key=file:${CMAKE_CURRENT_SOURCE_DIR}/plugins/data/key.txt FORBID s3cr3t)
add_plugin_test(secret-missing INPUT diagrams/hierarchy.graphml PLUGIN request DUMP_PLUGIN
  PARAMS prompt=x key=env:PLUGIN_TEST_UNSET EXPECTED 6)
# the model profile of a plugin: given, none, a value before it, not of the action, a key in
# place of its reference (EDIT-LLM-21/22)
add_plugin_test(llm-profile INPUT diagrams/hierarchy.graphml PLUGIN ask:send PATHS llm DUMP_PLUGIN
  LLM_PROFILE plugins/data/profile.json ENV PLUGIN_TEST_SECRET=s3cr3t FORBID s3cr3t)
add_plugin_test(llm-none INPUT diagrams/hierarchy.graphml PLUGIN ask:send PATHS llm DUMP_PLUGIN)
add_plugin_test(llm-value INPUT diagrams/hierarchy.graphml PLUGIN ask:send PATHS llm DUMP_PLUGIN
  LLM_PROFILE plugins/data/profile.json PARAMS name=other-model ENV PLUGIN_TEST_SECRET=s3cr3t)
add_plugin_test(llm-off INPUT diagrams/hierarchy.graphml PLUGIN ask:count PATHS llm DUMP_PLUGIN
  LLM_PROFILE plugins/data/profile.json)
add_plugin_test(llm-key INPUT diagrams/hierarchy.graphml PLUGIN ask:send PATHS llm
  LLM_PROFILE plugins/data/profile-key.json EXPECTED 1 FORBID s3cr3t)
# the use of the model the plugin tells, of a failed run too; what cannot be read fails no run (EDIT-PLUG-73)
add_plugin_test(llm-usage INPUT diagrams/hierarchy.graphml PLUGIN ask:spend PATHS llm DUMP_PLUGIN
  LLM_PROFILE plugins/data/profile.json ENV PLUGIN_TEST_SECRET=s3cr3t EXPECTED 6)
add_plugin_test(llm-usage-bad INPUT diagrams/hierarchy.graphml PLUGIN ask:spend-badly PATHS llm DUMP_PLUGIN)
# the usage errors (EDIT-PLUG-27)
add_plugin_test(usage-required INPUT diagrams/hierarchy.graphml PLUGIN request EXPECTED 1)
add_plugin_test(usage-bad-int INPUT diagrams/hierarchy.graphml PLUGIN vars:all PARAMS count=x EXPECTED 1)
add_plugin_test(usage-range INPUT diagrams/hierarchy.graphml PLUGIN vars:all PARAMS count=11 EXPECTED 1)
add_plugin_test(usage-enum INPUT diagrams/hierarchy.graphml PLUGIN vars:all PARAMS mode=medium EXPECTED 1)
add_plugin_test(usage-unknown-param INPUT diagrams/hierarchy.graphml PLUGIN vars:all PARAMS nope=1 EXPECTED 1)
add_plugin_test(usage-unknown-plugin INPUT diagrams/hierarchy.graphml PLUGIN nope EXPECTED 1)
add_plugin_test(usage-unknown-action INPUT diagrams/hierarchy.graphml PLUGIN vars:nope EXPECTED 1)
add_plugin_test(usage-ambiguous INPUT diagrams/hierarchy.graphml PLUGIN vars EXPECTED 1)
add_plugin_test(usage-rejected INPUT diagrams/hierarchy.graphml PLUGIN api2 PATHS rejected EXPECTED 1)
# the results (EDIT-PLUG-12..17)
add_plugin_test(replace INPUT diagrams/hierarchy.graphml PLUGIN edit:rename DUMP SAVE)
add_plugin_test(replace-stack INPUT diagrams/hierarchy.graphml PLUGIN edit:rename DUMP_PLUGIN DUMP_STACK)
add_plugin_test(replace-same INPUT diagrams/hierarchy.graphml PLUGIN edit:same DUMP_PLUGIN DUMP_STACK)
add_plugin_test(replace-inspect INPUT diagrams/hierarchy.graphml PLUGIN edit:rename DUMP_PLUGIN
  INSPECT EXPECTED 6)
add_plugin_test(diagnostics-inspect INPUT diagrams/choice.graphml PLUGIN checker:check DUMP_PLUGIN INSPECT)
add_plugin_test(new-document INPUT diagrams/hierarchy.graphml PLUGIN maker DUMP_PLUGIN DUMP_TABS)
add_plugin_test(new-document-empty PLUGIN maker DUMP_PLUGIN DUMP_TABS)
add_plugin_test(new-document-save INPUT diagrams/hierarchy.graphml PLUGIN maker DUMP_PLUGIN SAVE)
add_plugin_test(diagnostics INPUT diagrams/choice.graphml PLUGIN checker:check DUMP_PLUGIN)
add_plugin_test(diagnostics-bad INPUT diagrams/choice.graphml PLUGIN checker:bad DUMP_PLUGIN EXPECTED 6)
add_plugin_test(files INPUT diagrams/hierarchy.graphml PLUGIN files PARAMS dir=<work>/out DUMP_PLUGIN CLEAN)
add_plugin_test(files-changed INPUT diagrams/hierarchy.graphml PLUGIN files PARAMS dir=<work>
  SEED plugins/data/prompt.md>README DUMP_PLUGIN)
# the open result (EDIT-PLUG-65)
add_plugin_test(open PLUGIN opener:project PARAMS dir=<work>/out name=demo DUMP_PLUGIN DUMP_TABS CLEAN)
add_plugin_test(open-tab INPUT diagrams/hierarchy.graphml PLUGIN opener:project PARAMS dir=<work>/out
  name=demo DUMP_PLUGIN DUMP_TABS CLEAN)
add_plugin_test(open-two PLUGIN opener:two PARAMS dir=<work>/out DUMP_PLUGIN DUMP_TABS CLEAN)
add_plugin_test(open-text PLUGIN opener:notes PARAMS dir=<work>/out DUMP_PLUGIN DUMP_TABS CLEAN)
add_plugin_test(open-missing PLUGIN opener:missing PARAMS dir=<work>/out DUMP_PLUGIN DUMP_TABS CLEAN
  EXPECTED 6)
add_plugin_test(open-rundir PLUGIN opener:rundir DUMP_PLUGIN DUMP_TABS EXPECTED 6)
add_plugin_test(open-no-list PLUGIN opener:none DUMP_PLUGIN DUMP_TABS EXPECTED 6)
add_plugin_test(open-empty PLUGIN opener:empty DUMP_PLUGIN DUMP_TABS)
# a machine parameter: the current machine, else the first; a shared name by its id (EDIT-PLUG-66)
add_plugin_test(machine-default INPUT diagrams/two-sm-bordered.graphml PLUGIN machines:show DUMP_PLUGIN)
add_plugin_test(machine-select INPUT diagrams/two-sm-bordered.graphml
  SCRIPT scripts/plugin-machine-select.script PLUGIN machines:show DUMP_PLUGIN)
add_plugin_test(machine-given INPUT diagrams/two-sm-bordered.graphml PLUGIN machines:show
  PARAMS main=Elsewhere DUMP_PLUGIN)
add_plugin_test(machine-shared INPUT diagrams/machines-shared.graphml PLUGIN machines:show DUMP_PLUGIN)
add_plugin_test(machine-none PLUGIN machines:show DUMP_PLUGIN)
# the failures leave the document untouched (EDIT-PLUG-18..20)
add_plugin_test(exit-code INPUT diagrams/hierarchy.graphml PLUGIN edit:exit3 DUMP_PLUGIN DUMP_STACK EXPECTED 6)
add_plugin_test(exit-ok INPUT diagrams/hierarchy.graphml PLUGIN codes DUMP_PLUGIN)
add_plugin_test(crash INPUT diagrams/hierarchy.graphml PLUGIN edit:crash DUMP_PLUGIN EXPECTED 6)
add_plugin_test(timeout INPUT diagrams/hierarchy.graphml PLUGIN edit:slow DUMP_PLUGIN DUMP_STACK EXPECTED 6)
add_plugin_test(garbage INPUT diagrams/hierarchy.graphml PLUGIN edit:garbage DUMP_PLUGIN DUMP_STACK EXPECTED 6)
add_plugin_test(empty-output INPUT diagrams/hierarchy.graphml PLUGIN edit:empty DUMP_PLUGIN EXPECTED 6)
add_plugin_test(missing-output INPUT diagrams/hierarchy.graphml PLUGIN edit:missing DUMP_PLUGIN EXPECTED 6)
add_plugin_test(load-strict INPUT diagrams/hierarchy.graphml PLUGIN edit:strict DUMP_PLUGIN EXPECTED 6)
add_plugin_test(load-lenient INPUT diagrams/hierarchy.graphml PLUGIN edit:lenient DUMP_PLUGIN)
add_plugin_test(load-reconstruct INPUT diagrams/hierarchy.graphml PLUGIN edit:repair DUMP_PLUGIN SAVE)
add_plugin_test(load-plain INPUT diagrams/hierarchy.graphml PLUGIN edit:no-repair DUMP_PLUGIN EXPECTED 6)
add_plugin_test(unsupported INPUT diagrams/hierarchy.graphml PLUGIN edit:unsupported DUMP_PLUGIN DUMP_STACK EXPECTED 6)
# save and cwd: document (EDIT-PLUG-25), the program lookup (EDIT-PLUG-1/4)
add_plugin_test(save-cwd INPUT <work>/hierarchy.graphml SEED diagrams/hierarchy.graphml>hierarchy.graphml
  SCRIPT scripts/plugin-rename.script PLUGIN docdir DUMP_PLUGIN DUMP_STACK)
add_plugin_test(save-untitled PLUGIN docdir DUMP_PLUGIN EXPECTED 6)
add_plugin_test(relative INPUT diagrams/hierarchy.graphml PLUGIN relative DUMP_PLUGIN)
add_plugin_test(interp-prefs INPUT diagrams/hierarchy.graphml PLUGIN interp DUMP_PLUGIN CONFIG ${PLUGIN_CONFIG_DIR})
add_plugin_test(interp-missing INPUT diagrams/hierarchy.graphml PLUGIN nointerp DUMP_PLUGIN EXPECTED 6)
add_plugin_test(shadow-run INPUT diagrams/hierarchy.graphml PLUGIN echo PATHS shadow main DUMP_PLUGIN)
# sessions, plugin level 2 (EDIT-PLUG-36..49): the helper answers from a script
add_plugin_test(list-session LIST PATHS session)
add_plugin_test(session-step INPUT diagrams/lift.graphml PLUGIN stepper:step PATHS session
  SESSION scripts/session-step.session DUMP_PLUGIN DUMP_SESSION)
add_plugin_test(session-ask INPUT diagrams/lift.graphml PLUGIN asker:run PATHS session
  SESSION scripts/session-ask.session DUMP_PLUGIN DUMP_SESSION)
# the context of a run and its edits, session protocol 3 (EDIT-PLUG-70/71)
add_plugin_test(context-list LIST PATHS context)
add_plugin_test(context-request INPUT diagrams/lift.graphml PLUGIN context:show PATHS context
  CONTEXT diagrams/geometry.graphml diagrams/lift.graphml DUMP_PLUGIN)
add_plugin_test(context-none INPUT diagrams/lift.graphml PLUGIN context:none PATHS context DUMP_PLUGIN)
add_plugin_test(context-apply INPUT diagrams/lift.graphml PLUGIN context:edit PATHS context
  SESSION scripts/context-apply.session DUMP_PLUGIN DUMP_SESSION DUMP_STACK)
add_plugin_test(context-reject INPUT diagrams/lift.graphml PLUGIN context:edit PATHS context
  SESSION scripts/context-reject.session DUMP_SESSION DUMP_STACK)
add_plugin_test(context-direct INPUT diagrams/lift.graphml PLUGIN context:edit PATHS context EDITS direct
  SESSION scripts/context-direct.session DUMP_SESSION DUMP_STACK)
add_plugin_test(context-ask INPUT diagrams/lift.graphml PLUGIN context:edit PATHS context EDITS ask
  SESSION scripts/context-direct.session DUMP_SESSION DUMP_STACK)
add_plugin_test(context-read INPUT diagrams/lift.graphml PLUGIN context:read PATHS context
  CONTEXT texts/notes.md SESSION scripts/context-read.session DUMP_SESSION)
add_plugin_test(context-project INPUT projects/box/box.graphml PLUGIN context:project PATHS context
  CONTEXT project SESSION scripts/context-read.session DUMP_SESSION)
add_plugin_test(context-bad-edits INPUT diagrams/lift.graphml PLUGIN context:show PATHS context EDITS all EXPECTED 1)
add_plugin_test(session-replaced INPUT diagrams/lift.graphml PLUGIN stepper:run PATHS session DUMP_PLUGIN)
add_plugin_test(session-no-script INPUT diagrams/lift.graphml PLUGIN stepper:step PATHS session EXPECTED 1)
add_plugin_test(session-bad-model INPUT diagrams/lift.graphml PLUGIN badmodel:run PATHS session
  SESSION scripts/session-fail.session DUMP_PLUGIN EXPECTED 6)
add_plugin_test(session-expect INPUT diagrams/lift.graphml PLUGIN stepper:step PATHS session
  SESSION scripts/session-fail.session DUMP_SESSION EXPECTED 6)
add_plugin_test(session-observed INPUT diagrams/lift.graphml PLUGIN observer:watch PATHS session
  SESSION scripts/session-observed.session DUMP_PLUGIN DUMP_SESSION)

# the conditions (EDIT-PLUG-50..54): requires at the scan, when on the document
add_plugin_test(list-conditions LIST PATHS conditions ENV "CYBERIADA_TEST_TOKEN=")
add_plugin_test(list-conditions-env LIST PATHS conditions ENV "CYBERIADA_TEST_TOKEN=1")
add_plugin_test(conditions-sm INPUT diagrams/hierarchy.graphml PLUGIN actions:sm PATHS conditions DUMP_PLUGIN)
add_plugin_test(conditions-reason INPUT diagrams/hierarchy.graphml PLUGIN actions:fa PATHS conditions
  DUMP_PLUGIN EXPECTED 6)
add_plugin_test(conditions-fa-valid INPUT diagrams/fa-turnstile.graphml PLUGIN actions:fa-valid
  PATHS conditions DUMP_PLUGIN)
add_plugin_test(conditions-fa-invalid INPUT diagrams/fa-empty-event.graphml PLUGIN actions:fa-valid
  PATHS conditions DUMP_PLUGIN EXPECTED 6)
add_plugin_test(conditions-unsaved INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-rename.script
  PLUGIN actions:saved PATHS conditions DUMP_PLUGIN EXPECTED 6)
add_plugin_test(conditions-meta-fill INPUT diagrams/hierarchy.graphml PLUGIN actions:python-fill
  PATHS conditions DUMP_PLUGIN)
add_plugin_test(conditions-tool INPUT diagrams/hierarchy.graphml PLUGIN actions:tool PATHS conditions
  DUMP_PLUGIN EXPECTED 6)
add_plugin_test(conditions-chain INPUT diagrams/hierarchy.graphml PLUGIN chain PATHS conditions
  DUMP_PLUGIN EXPECTED 6)
# the git token (EDIT-PLUG-55): a .git directory made by the test, so the cases do not
# depend on the work tree the build directory may sit in
add_plugin_test(conditions-git INPUT <work>/repo/sub/hierarchy.graphml
  SEED diagrams/hierarchy.graphml>repo/sub/hierarchy.graphml MARKERS repo/.git
  PLUGIN git:in PATHS git DUMP_PLUGIN)
add_plugin_test(conditions-not-git INPUT <work>/repo/sub/hierarchy.graphml
  SEED diagrams/hierarchy.graphml>repo/sub/hierarchy.graphml MARKERS repo/.git
  PLUGIN git:out PATHS git DUMP_PLUGIN EXPECTED 6)
# the modes of an action (EDIT-PLUG-56), a text tab (EDIT-PLUG-57), the diff result
# (EDIT-PLUG-58) and an unknown one (EDIT-PLUG-59)
add_plugin_test(list-modes LIST PATHS modes)
add_plugin_test(modes-default-inspect INPUT diagrams/hierarchy.graphml PLUGIN modes:default PATHS modes
  DUMP_PLUGIN INSPECT EXPECTED 6)
add_plugin_test(modes-refused INPUT diagrams/hierarchy.graphml PLUGIN modes:text PATHS modes
  DUMP_PLUGIN EXPECTED 6)
add_plugin_test(modes-future INPUT diagrams/hierarchy.graphml PLUGIN modes:future PATHS modes
  DUMP_PLUGIN EXPECTED 6)
add_plugin_test(modes-mixed INPUT diagrams/hierarchy.graphml PLUGIN modes:mixed PATHS modes DUMP_PLUGIN)
add_plugin_test(modes-next INPUT diagrams/hierarchy.graphml PLUGIN modes:next PATHS modes
  DUMP_PLUGIN EXPECTED 6)
add_plugin_test(modes-inspection INPUT diagrams/hierarchy.graphml PLUGIN modes:inspect PATHS modes
  DUMP_PLUGIN INSPECT)
add_plugin_test(modes-text-replace INPUT texts/notes.md PLUGIN modes:text PATHS modes DUMP)
add_plugin_test(modes-text-same INPUT texts/notes.md PLUGIN modes:same PATHS modes DUMP)
add_plugin_test(modes-text-new INPUT texts/notes.md PLUGIN modes:new-text PATHS modes DUMP DUMP_TABS)
add_plugin_test(modes-text-input INPUT texts/blink.cpp PLUGIN modes:cat PATHS modes DUMP_PLUGIN)
add_plugin_test(diff-result INPUT diagrams/geometry.graphml PLUGIN modes:base PATHS modes DUMP DUMP_TABS)
add_plugin_test(diff-result-label INPUT diagrams/geometry.graphml PLUGIN modes:base PATHS modes
  PARAMS revision=v1.0 DUMP)
add_plugin_test(diff-result-empty INPUT diagrams/geometry.graphml PLUGIN modes:empty-base PATHS modes DUMP)
add_plugin_test(diff-result-missing INPUT diagrams/geometry.graphml PLUGIN modes:no-base PATHS modes
  DUMP_PLUGIN EXPECTED 6)
add_plugin_test(diff-text-result INPUT texts/notes.md PLUGIN modes:text-base PATHS modes DUMP DUMP_TABS)
# the languages of the plugins (EDIT-PLUG-60): a Lua source opens in its mode
add_plugin_test(list-lang LIST PATHS lang)
add_plugin_test(lang-open INPUT texts/script.lua PATHS lang DUMP DUMP_TABS)
add_plugin_test(lang-none INPUT texts/script.lua DUMP_TABS)
add_plugin_test(lang-run INPUT texts/script.lua PLUGIN lua-tools:run PATHS lang DUMP_PLUGIN)
add_plugin_test(conditions-git-untitled PLUGIN git:in PATHS git DUMP_PLUGIN EXPECTED 6)
# the plugin verb of the script (EDIT-PLUG-61..64): the runs numbered in the dumps, a
# session block, the actions on the active tab; the save verb (EDIT-DOC-11)
add_plugin_test(script-runs INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-runs.script
  DUMP_PLUGIN DUMP_STACK EXPECTED 6)
add_plugin_test(script-replace INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-replace.script
  DUMP_PLUGIN DUMP_STACK)
add_plugin_test(script-refused INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-refused.script
  PATHS conditions EXPECTED 4)
add_plugin_test(script-unknown INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-unknown.script
  EXPECTED 4)
add_plugin_test(script-bad-value INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-bad-value.script
  EXPECTED 4)
add_plugin_test(script-unclosed INPUT diagrams/hierarchy.graphml SCRIPT scripts/plugin-unclosed.script
  EXPECTED 4)
add_plugin_test(script-session INPUT diagrams/lift.graphml SCRIPT scripts/plugin-session.script
  PATHS session DUMP_PLUGIN DUMP_SESSION)
add_plugin_test(script-session-expect INPUT diagrams/lift.graphml SCRIPT scripts/plugin-session-expect.script
  PATHS session DUMP_PLUGIN EXPECTED 6)
add_plugin_test(script-session-no-end INPUT diagrams/lift.graphml SCRIPT scripts/plugin-session-no-end.script
  PATHS session EXPECTED 4)
add_plugin_test(script-diff INPUT diagrams/geometry.graphml SCRIPT scripts/plugin-diff.script PATHS modes
  DUMP DUMP_TABS DUMP_ACTIONS)
add_plugin_test(script-text-diff INPUT texts/notes.md SCRIPT scripts/plugin-text-diff.script PATHS modes
  DUMP DUMP_TABS)
add_plugin_test(script-diff-switch INPUT diagrams/geometry.graphml SCRIPT scripts/plugin-diff-switch.script
  PATHS modes DUMP_PLUGIN DUMP_TABS DUMP_ACTIONS)
add_plugin_test(script-text INPUT texts/notes.md SCRIPT scripts/plugin-text.script PATHS modes DUMP)
add_plugin_test(actions INPUT diagrams/hierarchy.graphml PATHS conditions DUMP_PLUGIN DUMP_ACTIONS
  ENV "CYBERIADA_TEST_TOKEN=")
add_plugin_test(save INPUT <work>/hierarchy.graphml SEED diagrams/hierarchy.graphml>hierarchy.graphml
  SCRIPT scripts/plugin-save.script PATHS conditions DUMP_PLUGIN DUMP_TABS)
# Save As writes into the work dir, so the script is written here with its path
set(SAVE_AS_SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/scripts/plugin-save-as.script)
file(WRITE ${SAVE_AS_SCRIPT} "# Save As names the file of an untitled document (EDIT-DOC-11)\n"
  "new-sm G0\nsave ${CMAKE_CURRENT_BINARY_DIR}/plugin-work/save-as/saved.graphml\nplugin actions:saved\n")
add_plugin_test(save-as SCRIPT ${SAVE_AS_SCRIPT} PATHS conditions DUMP_PLUGIN DUMP_TABS CLEAN)
# an open result in the script; a listed file already open gets the focus (EDIT-PLUG-65)
set(OPEN_SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/scripts/plugin-open.script)
set(_open_out ${CMAKE_CURRENT_BINARY_DIR}/plugin-work/script-open/out)
file(WRITE ${OPEN_SCRIPT} "# the documents of an open result (EDIT-PLUG-65)\n"
  "plugin opener:project dir=\"${_open_out}\" name=demo\nnew-document\n"
  "plugin opener:list path=\"${_open_out}/demo/demo.graphml\"\n")
add_plugin_test(script-open SCRIPT ${OPEN_SCRIPT} DUMP_PLUGIN DUMP_TABS CLEAN)

# the plugin core (the descriptors, the values and the runner over the helper),
# the plugin window, the records (EDIT-DATA-3..8) and the modes (EDIT-PLUG-56..60)
# read the helper path and the plugin dir at compile time; the defs ride the whole
# runner, harmless to the translation units that do not read them
target_compile_definitions(l4 PRIVATE
  PLUGIN_TEST_DIR="${PLUGIN_TEST_DIR}"
  PLUGIN_HELPER="${PLUGIN_TEST_DIR}/bin/plugin-helper${CMAKE_EXECUTABLE_SUFFIX}")
add_dependencies(l4 plugin-helper)

add_l4_test(plugin-core)
add_l4_test(plugins)
add_l4_test(record)
add_l4_test(records)
add_l4_test(plugin-modes)

# Test labels: the layer x area matrix of docs/TESTING.md, mechanized so one
# column or row can be run alone, e.g. `ctest -L area:arch`, `ctest -L layer:l4`.
# Both are derived from the test name, which already carries the layer prefix
# and the subsystem token; a name of no known subsystem gets area:core. The pass
# is central so every case - the ones added outside a function too - is covered.
function(_cyb_test_layer name out)
  set(layer l2)
  if(name MATCHES "^polygon-")
    set(layer polygon)
  elseif(name MATCHES "^l0-")
    set(layer l0)
  elseif(name MATCHES "^l1-")
    set(layer l1)
  elseif(name MATCHES "^l2-")
    set(layer l2)
  elseif(name MATCHES "^l3-")
    set(layer l3)
  elseif(name MATCHES "^l4-")
    set(layer l4)
  elseif(name MATCHES "^text-")
    set(layer text)
  elseif(name MATCHES "^stack-" OR name MATCHES "^undo-")
    set(layer undo)
  elseif(name MATCHES "^reconstruct-")
    set(layer reconstruct)
  elseif(name MATCHES "^inspect-render-")
    set(layer l3)
  elseif(name MATCHES "^arch-dump-")
    set(layer l1)
  elseif(name MATCHES "^arch-render-")
    set(layer l3)
  elseif(name MATCHES "^export-svg-metadata")
    set(layer l3)
  elseif(name MATCHES "^plugin-")
    set(layer plugin)
  elseif(name MATCHES "^meta-")
    set(layer l1)
  endif()
  set(${out} ${layer} PARENT_SCOPE)
endfunction()

function(_cyb_test_area name out)
  string(REGEX REPLACE "^(l0|l1|l2|l3|l4)-" "" base "${name}")
  string(REGEX REPLACE "^strict-" "" base "${base}")
  string(REGEX REPLACE "-.*$" "" tok "${base}")
  set(area core)
  if(tok MATCHES "^(arch|implicit|schemes)$")
    set(area arch)
  elseif(tok MATCHES "^(data|quantities)$")
    set(area data)
  elseif(tok MATCHES "^(record|records|calibration|calibrate)$")
    set(area record)
  elseif(tok MATCHES "^(git|repository)$")
    set(area git)
  elseif(tok MATCHES "^(plugin|plugins)$")
    set(area plugin)
  elseif(tok MATCHES "^(project|elements|platforms|context|interface)$")
    set(area project)
  elseif(tok MATCHES "^(check|checks)$")
    set(area check)
  elseif(tok STREQUAL "sync")
    set(area sync)
  elseif(tok MATCHES "^(md|markdown|outline)$")
    set(area markdown)
  elseif(tok MATCHES "^(mode|modes|json)$")
    set(area mode)
  elseif(tok STREQUAL "indent")
    set(area indent)
  elseif(tok STREQUAL "keys")
    set(area keys)
  elseif(tok MATCHES "^(color|colors)$")
    set(area color)
  elseif(tok MATCHES "^(auto|autoreplace|text|highlight|language|translation)$")
    set(area text)
  elseif(tok STREQUAL "textdiff")
    set(area diff)
  elseif(tok STREQUAL "find")
    set(area find)
  elseif(tok STREQUAL "assistant")
    set(area assistant)
  elseif(tok MATCHES "^(disk|tabs)$")
    set(area doc)
  elseif(tok STREQUAL "model")
    set(area model)
  elseif(tok STREQUAL "scene")
    set(area scene)
  elseif(tok MATCHES "^(save|export)$")
    set(area io)
  elseif(tok STREQUAL "inspect")
    set(area inspect)
  elseif(tok STREQUAL "polygon")
    set(area polygon)
  endif()
  set(${out} ${area} PARENT_SCOPE)
endfunction()

# the TESTS directory property lists every case added above (CMake 3.12+)
if(NOT CMAKE_VERSION VERSION_LESS 3.12)
  get_property(_cyb_all_tests DIRECTORY PROPERTY TESTS)
  foreach(_t ${_cyb_all_tests})
    _cyb_test_layer(${_t} _layer)
    _cyb_test_area(${_t} _area)
    set_property(TEST ${_t} APPEND PROPERTY LABELS "layer:${_layer}" "area:${_area}")
  endforeach()
endif()
