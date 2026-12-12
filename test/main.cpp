/***************************************************************************
 * Copyright (c) 2023, xeus-cpp contributors
 *
 * Distributed under the terms of the BSD 3-Clause License.
 *
 * The full license is in the file LICENSE, distributed with this software.
 ****************************************************************************/

#define DOCTEST_CONFIG_IMPLEMENT
#include <iostream>

#include "doctest/doctest.h"

int main(int argc, char** argv)
{
    // Bind a dedicated ostream to the original stdout buffer before creating
    // doctest::Context so it outlives the context and doctest output is not
    // swallowed when xcpp::interpreter redirects std::cout during tests.
    std::ostream doctest_cout(std::cout.rdbuf());
    doctest::Context context;

    // Set options to show more detailed test output
    context.setOption("success", true);
    context.setOption("force-colors", true);

    context.applyCommandLine(argc, argv);
    context.setAsDefaultForAssertsOutOfTestCases();

    const auto* opts = doctest::getContextOptions();
    if (opts != nullptr && !opts->quiet && opts->out.size() == 0)
    {
        context.setCout(&doctest_cout);
    }

    int res = context.run();

    return res;
}
