/*
 * Copyright (C) 2014 Cloudius Systems, Ltd.
 *
 * This work is open source software, licensed under the terms of the
 * BSD license as described in the LICENSE file in the top-level directory.
 */

// Tests for printf() and related functions.
//
// To compile on Linux, use: g++ -g -std=c++11 tst-printf.cc


#include <string>
#include <iostream>

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

static int tests = 0, fails = 0;

static void report(bool ok, std::string msg)
{
    ++tests;
    fails += !ok;
    std::cout << (ok ? "PASS" : "FAIL") << ": " << msg << "\n";
}

// Strangely, it appears (?) that if the format is a constant, gcc
// doesn't call our snprintf() function at all and replaces it by
// some builtin. So we need to use this variable
const char *format = "%s";


std::string print(const char* fmt, ...){
    int size = 512;
    char* buffer = 0;
    buffer = new char[size];
    va_list vl;
    va_start(vl, fmt);
    int nsize = vsnprintf(buffer, size, fmt, vl);
    if(size<=nsize){ //fail delete buffer and try again
        delete[] buffer;
        buffer = 0;
        buffer = new char[nsize+1]; //+1 for /0
        nsize = vsnprintf(buffer, size, fmt, vl);
    }
    std::string ret(buffer);
    va_end(vl);
    delete[] buffer;
    return ret;
}


// Leave INT_MIN all over the stack that the next function call will use.
static __attribute__((noinline)) void fill_stack()
{
    volatile int stack[2048];
    for (auto& i : stack) {
        i = INT_MIN;
    }
}

int main(int ac, char** av)
{
    // Test that when snprintf is given a >32-bit length, including -1,
    // it works rather than not copying and returning EOVERFLOW.
    // Posix mandates this EOVERFLOW, and it makes sense, but glibc
    // doesn't do it, as this test demonstrate, and neither should we.
    const char *source = "hello";
    char dest[100];
    report(snprintf(dest, -1, format, source) == 5, "snprintf with n=-1");
    report(strcmp(source, dest) == 0, "strcmp that result");
    char dest2[100];
    report(snprintf(dest2, 1ULL<<40, format, source) == 5, "snprintf with n=2^40");
    report(strcmp(source, dest2) == 0, "strcmp that result");

    // Posix states that the "L" prefix is for long double, and "ll" is
    // for long long int, but in Linux glibc these are actually synonyms,
    // and either can be used
    // Test that the L format prefix, for "long double", works
    long double d = 123.456;
    long long int i = 123456;
    report(print("%Lf", d) == "123.456000", "Lf");
    report(print("%llf", d) == "123.456000", "llf");
    report(print("%Ld", i) == "123456", "Ld");
    report(print("%lld", i) == "123456", "lld");

    // %m takes no argument, but its precision can be a numbered one.
    const char *m_precision = "%.*1$m";
    fill_stack();
    errno = EINVAL;
    report(snprintf(dest, sizeof(dest), m_precision, 7) == 7 &&
        !strcmp(dest, "Invalid"), "numbered precision of %m");

    // INT_MIN asks for 2^31 columns, one more than printf() can count.
    const char *width = "%*d";
    errno = 0;
    report(snprintf(dest, sizeof(dest), width, INT_MIN, 1) == -1 &&
        errno == EOVERFLOW, "width of INT_MIN");

    // printf() reads the format twice, first to learn the types of the
    // numbered arguments.  It must not use their values then.
    const char *numbered_width = "%1$*2$d";
    fill_stack();
    report(snprintf(dest, sizeof(dest), numbered_width, 42, 5) == 5 &&
        !strcmp(dest, "   42"), "numbered width");

    std::cout << "SUMMARY: " << tests << " tests, " << fails << " failures\n";
    return (fails != 0);
}
