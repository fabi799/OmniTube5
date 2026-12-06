#include <juce_core/juce_core.h>
#include <iostream>

int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure(false);
    runner.runAllTests();

    int totalFailures = 0;
    const int numResults = runner.getNumResults();
    for (int i = 0; i < numResults; ++i)
    {
        if (const auto* result = runner.getResult(i))
            totalFailures += result->failures;
    }

    std::cout << "OmniTube5Tests finished: " << numResults << " test suites, "
              << totalFailures << " failures." << std::endl;
    return totalFailures == 0 ? 0 : 1;
}
