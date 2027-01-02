/*
 * Copyright (C) 2015 Cloudius Systems, Ltd.
 *
 * This work is open source software, licensed under the terms of the
 * BSD license as described in the LICENSE file in the top-level directory.
 */

// To compile on Linux, use: g++ -g -pthread -std=c++11 tst-regex.cc

#include <iostream>

#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <glob.h>
#include <regex.h>
#include <regex>

static int tests = 0, fails = 0;

static void report(bool ok, std::string msg)
{
    ++tests;
    fails += !ok;
    std::cout << (ok ? "PASS" : "FAIL") << ": " << msg << "\n";
}

int main(int argc, char** argv)
{
    // Test that despite logic, Linux's regoff_t is 4 bytes, not 8 bytes, so
    // ours should be the same, if we want to be compatible with the Linux
    // ABI (so we can run programs compiled for Linux).
    report(sizeof(regoff_t) == 4, "sizeof(regoff_t) should 4, like in Linux");

    // Try that a simple regular expression usage works.
    regex_t reg;
    report(regcomp(&reg, "my name is ([a-zA-Z]*).*", REG_EXTENDED) == 0, "regcomp successful");
    regmatch_t matches[2];
    report(regexec(&reg, "my name is Nadav!", 2, matches, 0) == 0, "regexec successful");
    report(matches[0].rm_so == 0, "first match start-offset");
    report(matches[0].rm_eo == 17, "first match end-offset");
    report(matches[1].rm_so == 11, "second match start-offset");
    report(matches[1].rm_eo == 16, "second match end-offset");

    // Try that C++11's std::regex works. Issue #715 reported a crash when
    // an std::regex is constructed. We don't test anything beyond that yet.
    std::regex re(".*uid=([0-9]+).*");

    // The size of glob()'s result must not wrap around.  With GLOB_APPEND, a
    // glob() that lets it wrap around succeeds.  Without, it would go on to
    // write gl_offs null pointers.
    glob_t g;
    memset(&g, 0, sizeof(g));
    g.gl_offs = SIZE_MAX / sizeof(char *) + 1;
    report(glob("/no-such-file", GLOB_DOOFFS | GLOB_APPEND | GLOB_NOCHECK, nullptr, &g)
        == GLOB_NOSPACE, "glob with a huge gl_offs");

    // For n alternatives under k nested "*", musl counts n*n*k transitions,
    // here 2^32.  If that count wraps around, regcomp() writes past a small
    // allocation.  It may refuse the pattern.  glibc compiles it, in about
    // half a minute.
    std::string nested = "[" + std::string(1024, 'a') + "]" + std::string(4096, '*');
    regex_t big;
    int ret = regcomp(&big, nested.c_str(), REG_EXTENDED | REG_NOSUB);
    report(ret == 0 || ret == REG_ESPACE, "regcomp with 2^32 transitions");
    if (ret == 0) {
        regfree(&big);
    }

    std::cout << "SUMMARY: " << tests << " tests, " << fails << " failures\n";
    return fails != 0;
}
