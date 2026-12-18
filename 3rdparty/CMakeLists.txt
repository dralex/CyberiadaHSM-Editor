# the vendored libraries (README.md), compiled as they are

# md4c: the Markdown parser of both readers (docs/MARKDOWN.md, Reading)
add_library(md4c STATIC
  md4c/md4c.c md4c/md4c.h
)
target_include_directories(md4c PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/md4c)

if(CYBERIADA_WITH_MATH)
  # JKQTMathText with the parts of JKQTCommon it needs and the XITS fonts
  add_library(CyberiadaMathText STATIC
    jkqtmathtext/jkqtcommon/jkqtpcsstools.cpp
    jkqtmathtext/jkqtcommon/jkqtpdrawingtools.cpp
    jkqtmathtext/jkqtcommon/jkqtpenhancedpainter.cpp
    jkqtmathtext/jkqtcommon/jkqtpstringtools.cpp
    jkqtmathtext/jkqtmathtext/jkqtmathtext.cpp
    jkqtmathtext/jkqtmathtext/jkqtmathtexttools.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextboxinstructionnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextbracenode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextdecoratednode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextfracnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtexthorizontallistnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextinstructionnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextmatrixnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextmodifyenvironmentnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextnodetools.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextnoopnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextsqrtnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextsubsupernode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextsymbolnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtexttextnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextverbatimnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextverticallistnode.cpp
    jkqtmathtext/jkqtmathtext/nodes/jkqtmathtextwhitespacenode.cpp
    jkqtmathtext/jkqtmathtext/parsers/jkqtmathtextlatexparser.cpp
    jkqtmathtext/jkqtmathtext/parsers/jkqtmathtextparser.cpp
    # the fonts become the :/JKQTMathText/fonts resources, Q_INIT_RESOURCE(xits)
    jkqtmathtext/jkqtmathtext/resources/xits.qrc
  )
  target_include_directories(CyberiadaMathText PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/jkqtmathtext)
  target_compile_definitions(CyberiadaMathText PRIVATE JKQTMATHTEXT_COMPILED_WITH_XITS)
  target_link_libraries(CyberiadaMathText PUBLIC Qt5::Widgets)

  # JKQTPlotter with the graphs of the Records tab (docs/DATA.md), on the library above. Its Qt XML
  # and printing parts are left out; no OpenGL either, its headers are not on every build host
  add_library(CyberiadaPlot STATIC
    jkqtplotter/jkqtcommon/jkqtpbasicimagetools.cpp
    jkqtplotter/jkqtcommon/jkqtpdebuggingtools.cpp
    jkqtplotter/jkqtcommon/jkqtpgeometrytools.cpp
    jkqtplotter/jkqtcommon/jkqtpmathtools.cpp
    jkqtplotter/jkqtcommon/jkqttools.cpp
    jkqtplotter/jkqtmath/jkqtpalgorithms.cpp
    jkqtplotter/jkqtplotter/graphs/jkqtpimage.cpp
    jkqtplotter/jkqtplotter/graphs/jkqtpimagergb.cpp
    jkqtplotter/jkqtplotter/graphs/jkqtplines.cpp
    jkqtplotter/jkqtplotter/graphs/jkqtprange.cpp
    jkqtplotter/jkqtplotter/graphs/jkqtpscatter.cpp
    jkqtplotter/jkqtplotter/graphs/jkqtpspecialline.cpp
    jkqtplotter/jkqtplotter/gui/jkqtpenhancedspinboxes.cpp
    jkqtplotter/jkqtplotter/gui/jkqtpenhancedtableview.cpp
    jkqtplotter/jkqtplotter/gui/jkqtpgraphsmodel.cpp
    jkqtplotter/jkqtplotter/gui/jkvanishqtoolbar.cpp
    jkqtplotter/jkqtplotter/jkqtpbaseelements.cpp
    jkqtplotter/jkqtplotter/jkqtpbaseplotter.cpp
    jkqtplotter/jkqtplotter/jkqtpbaseplotterstyle.cpp
    jkqtplotter/jkqtplotter/jkqtpcoordinateaxes.cpp
    jkqtplotter/jkqtplotter/jkqtpcoordinateaxesstyle.cpp
    jkqtplotter/jkqtplotter/jkqtpdatastorage.cpp
    jkqtplotter/jkqtplotter/jkqtpgraphsbase.cpp
    jkqtplotter/jkqtplotter/jkqtpgraphsbaseerrors.cpp
    jkqtplotter/jkqtplotter/jkqtpgraphsbasestyle.cpp
    jkqtplotter/jkqtplotter/jkqtpgraphsbasestylingmixins.cpp
    jkqtplotter/jkqtplotter/jkqtpimagetools.cpp
    jkqtplotter/jkqtplotter/jkqtpkey.cpp
    jkqtplotter/jkqtplotter/jkqtpkeystyle.cpp
    jkqtplotter/jkqtplotter/jkqtplotter.cpp
    jkqtplotter/jkqtplotter/jkqtplotterstyle.cpp
    jkqtplotter/jkqtplotter/jkqtptools.cpp
    # the cursors and the icons, Q_INIT_RESOURCE(jkqtpbaseplotter)
    jkqtplotter/jkqtplotter/resources/jkqtpbaseplotter.qrc
  )
  target_include_directories(CyberiadaPlot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/jkqtplotter)
  target_compile_definitions(CyberiadaPlot PUBLIC JKQTPLOTTER_HAS_NO_PRINTSUPPORT PRIVATE QT_NO_OPENGL)
  target_link_libraries(CyberiadaPlot PUBLIC CyberiadaMathText Qt5::Widgets Qt5::Svg)
  # jkqtpkey.h uses std::unique_ptr without <memory>; Qt 5.15 includes it, Qt 5.12 does not
  if(MSVC)
    target_compile_options(CyberiadaPlot PRIVATE /FImemory)
  else()
    target_compile_options(CyberiadaPlot PRIVATE -include memory)
  endif()
  # the color tables exceed the limit of GCC for the debug information of the variables
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(jkqtplotter/jkqtcommon/jkqtpbasicimagetools.cpp PROPERTIES
      COMPILE_FLAGS -fno-var-tracking-assignments)
  endif()
endif()
