/* The single entry point of the in-process (L4) test runner: it picks the test
 * named by the first argument and hands the rest of the command line to QtTest,
 * so `l4 <name> [qtest args]` runs exactly what l4-<name> ran before (see
 * l4_runner.h and docs/TESTING.md). */
#include "l4_runner.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static std::map<std::string, L4RunFunction> &l4_registry()
{
    static std::map<std::string, L4RunFunction> registry;
    return registry;
}

void l4_register(const char *name, L4RunFunction run)
{
    l4_registry()[name] = run;
}

static void l4_list(FILE *out)
{
    for (const auto &entry : l4_registry())
        std::fprintf(out, " %s", entry.first.c_str());
    std::fprintf(out, "\n");
}

int main(int argc, char *argv[])
{
    if (argc < 2 || std::strcmp(argv[1], "--list") == 0) {
        std::fprintf(stdout, "usage: %s <test> [qtest arguments]\navailable tests:", argv[0]);
        l4_list(stdout);
        return argc < 2 ? 2 : 0;
    }

    auto it = l4_registry().find(argv[1]);
    if (it == l4_registry().end()) {
        std::fprintf(stderr, "unknown l4 test '%s'; available:", argv[1]);
        l4_list(stderr);
        return 2;
    }

    // drop the test name so QtTest sees only its own program name and arguments
    std::vector<char *> args;
    args.push_back(argv[0]);
    for (int i = 2; i < argc; ++i)
        args.push_back(argv[i]);
    return it->second(static_cast<int>(args.size()), args.data());
}
