/* Shared registration for the in-process (L4) tests.
 *
 * Every l4-<name>.cpp used to carry its own QTEST_MAIN, so each became a
 * separate executable statically linking the whole editor core. They now share
 * one runner binary (see tests/CMakeLists.txt and docs/TESTING.md): each file
 * ends with L4_TEST_MAIN(<name>, <TestClass>) instead of QTEST_MAIN, which
 * registers a run function under the ctest name; l4_main.cpp dispatches to it by
 * the first argument. The run function mirrors QTEST_MAIN_IMPL exactly, so a
 * test behaves as it did under its own main. */
#ifndef CYBERIADA_L4_RUNNER_H
#define CYBERIADA_L4_RUNNER_H

#include <QtTest/QtTest>
#include <QApplication>

typedef int (*L4RunFunction)(int argc, char *argv[]);

void l4_register(const char *name, L4RunFunction run);

struct L4Registrar {
    L4Registrar(const char *name, L4RunFunction run) { l4_register(name, run); }
};

// the body is QTEST_MAIN_IMPL (the QApplication branch) for the given class
#define L4_TEST_MAIN(NAME, TestObject) \
    static int l4_run_##TestObject(int argc, char *argv[]) \
    { \
        QT_PREPEND_NAMESPACE(QTest::Internal::callInitMain)<TestObject>(); \
        QApplication app(argc, argv); \
        app.setAttribute(Qt::AA_Use96Dpi, true); \
        QTEST_DISABLE_KEYPAD_NAVIGATION \
        TestObject tc; \
        QTEST_SET_MAIN_SOURCE_PATH \
        return QTest::qExec(&tc, argc, argv); \
    } \
    static L4Registrar l4_reg_##TestObject(NAME, &l4_run_##TestObject);

#endif
