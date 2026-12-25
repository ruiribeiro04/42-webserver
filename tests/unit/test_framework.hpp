#ifndef TEST_FRAMEWORK_HPP
#define TEST_FRAMEWORK_HPP

#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct TestCase
{
	std::string name;
	void (*function)();
};

inline std::vector<TestCase> &testRegistry()
{
	static std::vector<TestCase> cases;

	return cases;
}

struct TestRegistrar
{
	TestRegistrar(const std::string &name, void (*function)(void))
	{
		TestCase test;

		test.name = name;
		test.function = function;
		testRegistry().push_back(test);
	}
};

inline void failTest(const char *file, int line, const std::string &message)
{
	std::ostringstream text;

	text << file << ":" << line << ": " << message;
	throw std::runtime_error(text.str());
}

template <typename Actual, typename Expected>
void checkEqual(const Actual &actual, const Expected &expected, const char *file, int line)
{
	if (!(actual == expected))
	{
		std::ostringstream text;

		text << "got [" << actual << "], expected [" << expected << "]";
		failTest(file, line, text.str());
	}
}

#define TEST(suite, name)                                                                          \
	static void test_##suite##_##name();                                                           \
	static TestRegistrar registrar_##suite##_##name(#suite "." #name, test_##suite##_##name);      \
	static void test_##suite##_##name()

#define CHECK(condition)                                                                           \
	do                                                                                             \
	{                                                                                              \
		if (!(condition))                                                                          \
			failTest(__FILE__, __LINE__, "false: " #condition);                                    \
	} while (false)

#define CHECK_EQ(actual, expected) checkEqual((actual), (expected), __FILE__, __LINE__)

#endif
