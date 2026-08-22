cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui PrintSupport)

# ── QScintilla 封装层源文件 ──────────────────────────
file(GLOB QSCI_SOURCES
    qsciscintilla.cpp
    qsciscintillabase.cpp
    qsciabstractapis.cpp
    qsciapis.cpp
    qscicommand.cpp
    qscicommandset.cpp
    qscidocument.cpp
    qscilexer.cpp
    qscilexerasm.cpp
    qscilexeravs.cpp
    qscilexerbash.cpp
    qscilexerbatch.cpp
    qscilexercmake.cpp
    qscilexercoffeescript.cpp
    qscilexercpp.cpp
    qscilexercsharp.cpp
    qscilexercss.cpp
    qscilexercustom.cpp
    qscilexerd.cpp
    qscilexerdiff.cpp
    qscilexeredifact.cpp
    qscilexerfortran.cpp
    qscilexerfortran77.cpp
    qscilexerhex.cpp
    qscilexerhtml.cpp
    qscilexeridl.cpp
    qscilexerintelhex.cpp
    qscilexerjava.cpp
    qscilexerjavascript.cpp
    qscilexerjson.cpp
    qscilexerlua.cpp
    qscilexermakefile.cpp
    qscilexermarkdown.cpp
    qscilexermasm.cpp
    qscilexermatlab.cpp
    qscilexernasm.cpp
    qscilexeroctave.cpp
    qscilexerpascal.cpp
    qscilexerperl.cpp
    qscilexerpo.cpp
    qscilexerpostscript.cpp
    qscilexerpov.cpp
    qscilexerproperties.cpp
    qscilexerpython.cpp
    qscilexerruby.cpp
    qscilexerspice.cpp
    qscilexersql.cpp
    qscilexersrec.cpp
    qscilexertcl.cpp
    qscilexertekhex.cpp
    qscilexertex.cpp
    qscilexerverilog.cpp
    qscilexervhdl.cpp
    qscilexerxml.cpp
    qscilexeryaml.cpp
    qscimacro.cpp
    qscistyle.cpp
    qscistyledtext.cpp
    InputMethod.cpp
    ListBoxQt.cpp
    PlatQt.cpp
    SciAccessibility.cpp
    SciClasses.cpp
    ScintillaQt.cpp
    qsciprinter.cpp
)

# ── Scintilla 核心源文件 ──────────────────────────────
file(GLOB SCINTILLA_SRC "../scintilla/src/*.cpp")
file(GLOB SCINTILLA_LEXERS "../scintilla/lexers/*.cpp")
file(GLOB SCINTILLA_LEXLIB "../scintilla/lexlib/*.cpp")

add_library(qscintilla STATIC
    ${QSCI_SOURCES}
    ${SCINTILLA_SRC}
    ${SCINTILLA_LEXERS}
    ${SCINTILLA_LEXLIB}
)

# 显式声明所有 Qsci 和 Scintilla 头文件为 target sources，
# 确保 AUTOMOC 在 qscintilla 自己的编译阶段为其生成 moc。
file(GLOB QSCI_HEADERS "Qsci/*.h" "*.h")
file(GLOB SCINTILLA_HEADERS "../scintilla/include/*.h" "../scintilla/lexlib/*.h" "../scintilla/src/*.h")
target_sources(qscintilla PRIVATE ${QSCI_HEADERS} ${SCINTILLA_HEADERS})

target_include_directories(qscintilla PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Qsci
    ${CMAKE_SOURCE_DIR}/third_party/QScintilla_src-2.14.1/scintilla/include
    ${CMAKE_SOURCE_DIR}/third_party/QScintilla_src-2.14.1/scintilla/lexlib
    ${CMAKE_SOURCE_DIR}/third_party/QScintilla_src-2.14.1/scintilla/src
)

target_compile_definitions(qscintilla PRIVATE
    SCINTILLA_QT
    SCI_LEXER
    INCLUDE_DEPRECATED_FEATURES
)

target_link_libraries(qscintilla PUBLIC
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    Qt6::PrintSupport
)
