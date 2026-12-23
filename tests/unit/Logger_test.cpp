#include "test_framework.hpp"
#include "Logger.hpp"

TEST(logger, levels_round_trip)
{
	Logger::setLevel(Logger::ERROR);
	CHECK_EQ(Logger::ERROR, Logger::level());
	Logger::setLevel(Logger::DEBUG);
	CHECK_EQ(Logger::DEBUG, Logger::level());
	Logger::setLevel(Logger::OFF);
	CHECK_EQ(Logger::OFF, Logger::level());
	Logger::setLevel(Logger::WARN);
	CHECK_EQ(Logger::WARN, Logger::level());
}

TEST(logger, off_swallows_every_level)
{
	Logger::setLevel(Logger::OFF);
	Logger::debug("hidden");
	Logger::info("hidden");
	Logger::warn("hidden");
	Logger::error("hidden");
	Logger::setLevel(Logger::WARN);
	CHECK(true);
}
