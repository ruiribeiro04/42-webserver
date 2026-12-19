// tests/unit/test_framework.hpp
//
// Minimal, dependency-free unit-test framework for strict C++98.
//
// Design notes:
//   - registration happens through a function-local static registry, so there
//     is no static-initialisation-order problem across translation units;
//   - a failing assertion throws AssertionFailure, which the runner catches;
//   - macros are confined to tests/ (the project code prefers consts/methods);
//   - no iostream state is mutated globally by tests.

#ifndef TEST_FRAMEWORK_HPP
# define TEST_FRAMEWORK_HPP

# include <cstddef>
# include <exception>
# include <sstream>
# include <string>
# include <vector>

namespace testfw
{

class AssertionFailure : public std::exception
{
public:
	explicit AssertionFailure(const std::string &message) : _message(message) {}
	virtual ~AssertionFailure() throw() {}

	virtual const char *what() const throw() { return _message.c_str(); }

private:
	AssertionFailure();
	std::string _message;
};

struct TestCase
{
	std::string	name;
	void		(*function)();

	TestCase() : name(), function(NULL) {}
	TestCase(const std::string &test_name, void (*test_function)())
		: name(test_name), function(test_function) {}

	void	run() const { function(); }
};

inline std::vector<TestCase> &registry()
{
	static std::vector<TestCase> tests;
	return tests;
}

class Registrar
{
public:
	Registrar(const std::string &name, void (*function)())
	{
		registry().push_back(TestCase(name, function));
	}
};

template <typename T>
inline std::string toString(const T &value)
{
	std::ostringstream	out;

	out << value;
	return out.str();
}

// Throws an AssertionFailure annotated with file and line. Implemented as a
// function so the macros below never declare a local stream that could shadow
// a caller's variable.
inline void failAt(const std::string &message, const char *file, int line)
{
	std::ostringstream	out;

	out << file << ":" << line << ": " << message;
	throw AssertionFailure(out.str());
}

} // namespace testfw

# define TESTFW_FAIL(message) testfw::failAt((message), __FILE__, __LINE__)

# define CHECK(condition) \
	do { \
		if (!(condition)) \
			TESTFW_FAIL("check failed: " #condition); \
	} while (false)

# define REQUIRE(condition) CHECK(condition)

# define CHECK_EQ(left, right) \
	do { \
		if (!((left) == (right))) { \
			std::ostringstream testfw_detail; \
			testfw_detail << "check failed: " #left " == " #right \
				<< " (left: " << testfw::toString(left) \
				<< ", right: " << testfw::toString(right) << ")"; \
			TESTFW_FAIL(testfw_detail.str()); \
		} \
	} while (false)

# define CHECK_THROWS(expression, exception_type) \
	do { \
		bool testfw_caught = false; \
		try { \
			(void)(expression); \
		} catch (const exception_type &) { \
			testfw_caught = true; \
		} catch (...) { \
			TESTFW_FAIL("wrong exception type from: " #expression); \
		} \
		if (!testfw_caught) \
			TESTFW_FAIL("no exception thrown by: " #expression); \
	} while (false)

# define TEST(suite, name) \
	static void testfw_test_##suite##_##name(); \
	static testfw::Registrar testfw_registrar_##suite##_##name( \
		#suite "." #name, &testfw_test_##suite##_##name); \
	static void testfw_test_##suite##_##name()

#endif
