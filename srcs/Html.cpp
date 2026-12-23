#include "Html.hpp"

std::string	Html::escape(const std::string &value)
{
	std::string	escaped;

	escaped.reserve(value.size());
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		switch (value[index])
		{
		case '&':
			escaped += "&amp;";
			break;
		case '<':
			escaped += "&lt;";
			break;
		case '>':
			escaped += "&gt;";
			break;
		case '"':
			escaped += "&quot;";
			break;
		case '\'':
			escaped += "&#39;";
			break;
		default:
			escaped.push_back(value[index]);
			break;
		}
	}
	return (escaped);
}
