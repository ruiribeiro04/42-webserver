
#include "test_framework.hpp"

#include <iostream>

int main()
{
	const std::vector<TestCase> &cases = testRegistry();
	int failed = 0;

	for (std::size_t i = 0; i < cases.size(); ++i)
	{
		try
		{
			cases[i].function();
			std::cout << "ok   " << cases[i].name << "\n";
		}
		catch (const std::exception &error)
		{
			std::cout << "FAIL " << cases[i].name << ": " << error.what() << "\n";
			++failed;
		}
	}
	std::cout << "unit: " << cases.size() - static_cast<std::size_t>(failed) << " passed, "
			  << failed << " failed" << std::endl;
	return failed == 0 ? 0 : 1;
}
