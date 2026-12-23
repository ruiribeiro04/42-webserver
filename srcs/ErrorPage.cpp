#include "ErrorPage.hpp"

const int	ErrorPage::MIN_CODE = 400;
const int	ErrorPage::MAX_CODE = 599;

ErrorPage::ErrorPage(void) : _code(0), _path()
{
}

ErrorPage::ErrorPage(int code, const std::string &path)
	: _code(code), _path(path)
{
}

ErrorPage::ErrorPage(const ErrorPage &other)
	: _code(other._code), _path(other._path)
{
}

ErrorPage &ErrorPage::operator=(const ErrorPage &other)
{
	if (this != &other)
	{
		_code = other._code;
		_path = other._path;
	}
	return (*this);
}

ErrorPage::~ErrorPage(void)
{
}

int	ErrorPage::code(void) const
{
	return (_code);
}

const std::string	&ErrorPage::path(void) const
{
	return (_path);
}

bool	ErrorPage::isValidCode(int code)
{
	return (code >= MIN_CODE && code <= MAX_CODE);
}
