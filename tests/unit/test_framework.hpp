#ifndef TEST_FRAMEWORK_HPP
# define TEST_FRAMEWORK_HPP

// Minimal, dependency-free unit-test framework for strict C++98.
//
// Design notes:
//   - registration happens through a function-local static registry, so there
//     is no static-initialisation-order problem across translation units;
//   - a failing assertion throws TestAssertionFailure, which the runner
//     catches;
//   - macros are confined to tests/ (the project code prefers consts/methods);
//   - no iostream state is mutated globally by tests.

# include <cstddef>
# include <exception>
# include <sstream>
# include <string>
# include <vector>

class TestAssertionFailure : public std::exception
{
public:
	explicit TestAssertionFailure(const std::string &message)
		: _message(message)
	{
	}

	virtual ~TestAssertionFailure(void) throw()
	{
	}

	virtual const char *what(void) const throw()
	{
		return (_message.c_str());
	}

private:
	TestAssertionFailure(void);
	std::string	_message;
};

struct TestCase
{
	std::string	name;
	void		(*function)(void);

	TestCase(void) : name(), function(NULL)
	{
	}

	TestCase(const std::string &testName, void (*testFunction)(void))
		: name(testName), function(testFunction)
	{
	}

	TestCase(const TestCase &other)
		: name(other.name), function(other.function)
	{
	}

	TestCase &operator=(const TestCase &other)
	{
		if (this != &other)
		{
			name = other.name;
			function = other.function;
		}
		return (*this);
	}

	~TestCase(void)
	{
	}

	void	run(void) const
	{
		function();
	}
};

inline std::vector<TestCase>	&testRegistry(void)
{
	static std::vector<TestCase>	tests;

	return (tests);
}

class TestRegistrar
{
public:
	TestRegistrar(const std::string &name, void (*function)(void))
	{
		testRegistry().push_back(TestCase(name, function));
	}

private:
	TestRegistrar(void);
	TestRegistrar(const TestRegistrar &other);
	TestRegistrar &operator=(const TestRegistrar &other);
};

template <typename T>
inline std::string	testToString(const T &value)
{
	std::ostringstream	out;

	out << value;
	return (out.str());
}

// Throws a TestAssertionFailure annotated with file and line. Implemented as
// a function so the macros below never declare a local stream that could
// shadow a caller's variable.
inline void	testFailAt(const std::string &message, const char *file, int line)
{
	std::ostringstream	out;

	out << file << ":" << line << ": " << message;
	throw TestAssertionFailure(out.str());
}

# define CHECK(condition) \
	do \
	{ \
		if (!(condition)) \
		{ \
			testFailAt("check failed: " #condition, __FILE__, __LINE__); \
		} \
	} \
	while (false)

# define REQUIRE(condition) CHECK(condition)

# define CHECK_EQ(left, right) \
	do \
	{ \
		if (!((left) == (right))) \
		{ \
			std::ostringstream	test_detail; \
			test_detail << "check failed: " #left " == " #right \
				<< " (left: " << testToString(left) \
				<< ", right: " << testToString(right) << ")"; \
			testFailAt(test_detail.str(), __FILE__, __LINE__); \
		} \
	} \
	while (false)

# define CHECK_THROWS(expression, exception_type) \
	do \
	{ \
		bool	test_caught = false; \
		try \
		{ \
			(void)(expression); \
		} \
		catch (const exception_type &) \
		{ \
			test_caught = true; \
		} \
		catch (...) \
		{ \
			testFailAt("wrong exception type from: " #expression, \
				__FILE__, __LINE__); \
		} \
		if (!test_caught) \
		{ \
			testFailAt("no exception thrown by: " #expression, \
				__FILE__, __LINE__); \
		} \
	} \
	while (false)

# define TEST(suite, name) \
	static void	test_##suite##_##name(void); \
	static TestRegistrar	test_registrar_##suite##_##name( \
		#suite "." #name, &test_##suite##_##name); \
	static void	test_##suite##_##name(void)

#endif
