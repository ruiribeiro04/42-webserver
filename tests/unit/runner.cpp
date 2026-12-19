// Test runner: executes every registered test, reports failures on stderr and
// optionally writes a JSON report consumed by tools/dashboard.py.
//
// Usage: ./unit_tests [--json <path>] [--quiet]

#include "test_framework.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

struct UnitResult
{
	std::string	name;
	bool		passed;
	std::string	message;

	UnitResult(const std::string &testName, bool ok, const std::string &error)
		: name(testName), passed(ok), message(error)
	{
	}
};

static std::string	jsonEscape(const std::string &input)
{
	std::string	output;

	output.reserve(input.size() + 8);
	for (std::string::const_iterator it = input.begin(); it != input.end(); ++it)
	{
		switch (*it)
		{
		case '\\':
			output += "\\\\";
			break;
		case '"':
			output += "\\\"";
			break;
		case '\n':
			output += "\\n";
			break;
		case '\r':
			output += "\\r";
			break;
		case '\t':
			output += "\\t";
			break;
		default:
			output += *it;
			break;
		}
	}
	return (output);
}

static bool	writeJsonReport(const std::string &path,
	const std::vector<UnitResult> &results, int passed, int failed)
{
	std::ofstream	out(path.c_str());

	if (!out)
	{
		return (false);
	}
	out << "{\n";
	out << "  \"total\": " << results.size() << ",\n";
	out << "  \"passed\": " << passed << ",\n";
	out << "  \"failed\": " << failed << ",\n";
	out << "  \"tests\": [\n";
	for (std::size_t index = 0; index < results.size(); ++index)
	{
		const UnitResult	&result = results[index];

		out << "    {\"name\": \"" << jsonEscape(result.name) << "\", "
			<< "\"status\": \"" << (result.passed ? "passed" : "failed") << "\"";
		if (!result.passed)
		{
			out << ", \"error\": \"" << jsonEscape(result.message) << "\"";
		}
		out << "}";
		if (index + 1 < results.size())
		{
			out << ",";
		}
		out << "\n";
	}
	out << "  ]\n";
	out << "}\n";
	return (out.good());
}

int	main(int argc, char **argv)
{
	std::string	jsonPath;
	bool		quiet = false;

	for (int index = 1; index < argc; ++index)
	{
		if (std::strcmp(argv[index], "--json") == 0 && index + 1 < argc)
		{
			jsonPath = argv[++index];
		}
		else if (std::strcmp(argv[index], "--quiet") == 0)
		{
			quiet = true;
		}
		else
		{
			std::cerr << "usage: " << argv[0]
				<< " [--json <path>] [--quiet]\n";
			return (2);
		}
	}

	const std::vector<TestCase>	&cases = testRegistry();

	if (cases.empty())
	{
		std::cerr << "no tests registered\n";
		return (2);
	}

	std::vector<UnitResult>	results;
	int						passed = 0;
	int						failed = 0;

	for (std::vector<TestCase>::const_iterator it = cases.begin();
		it != cases.end(); ++it)
	{
		try
		{
			it->run();
			results.push_back(UnitResult(it->name, true, ""));
			++passed;
			if (!quiet)
			{
				std::cout << "ok   " << it->name << "\n";
			}
		}
		catch (const TestAssertionFailure &failure)
		{
			results.push_back(UnitResult(it->name, false, failure.what()));
			++failed;
			if (!quiet)
			{
				std::cout << "FAIL " << it->name << "\n";
			}
			std::cerr << it->name << ": " << failure.what() << "\n";
		}
		catch (const std::exception &error)
		{
			results.push_back(UnitResult(it->name, false,
				std::string("unexpected exception: ") + error.what()));
			++failed;
			if (!quiet)
			{
				std::cout << "FAIL " << it->name << "\n";
			}
			std::cerr << it->name << ": unexpected exception: "
				<< error.what() << "\n";
		}
		catch (...)
		{
			results.push_back(UnitResult(it->name, false,
				"unexpected non-standard exception"));
			++failed;
			if (!quiet)
			{
				std::cout << "FAIL " << it->name << "\n";
			}
			std::cerr << it->name << ": unexpected non-standard exception\n";
		}
	}

	if (!jsonPath.empty()
		&& !writeJsonReport(jsonPath, results, passed, failed))
	{
		std::cerr << "could not write report: " << jsonPath << "\n";
		return (2);
	}

	std::cout << "\n" << passed << " passed, " << failed << " failed\n";
	return (failed == 0 ? 0 : 1);
}
