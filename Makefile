NAME		:= webserv
CXX			:= c++
CXXFLAGS	:= -Wall -Wextra -Werror -std=c++98
CPPFLAGS	:= -Iincludes
BUILD		:= build

SRCS		:= \
	srcs/main.cpp \
	srcs/config/ConfigParser.cpp \
	srcs/config/ConfigSettings.cpp \
	srcs/config/ConfigTokens.cpp \
	srcs/config/ServerConfig.cpp \
	srcs/network/Client.cpp \
	srcs/network/ResponseSender.cpp \
	srcs/network/Server.cpp \
	srcs/network/Socket.cpp \
	srcs/http/BodyReader.cpp \
	srcs/http/HttpError.cpp \
	srcs/http/MimeType.cpp \
	srcs/http/Multipart.cpp \
	srcs/http/Pages.cpp \
	srcs/http/Request.cpp \
	srcs/http/RequestHandler.cpp \
	srcs/http/RequestParser.cpp \
	srcs/http/Response.cpp \
	srcs/http/Upload.cpp \
	srcs/http/Url.cpp \
	srcs/cgi/CgiProcess.cpp \
	srcs/cgi/CgiProtocol.cpp \
	srcs/utils/FileSystem.cpp \
	srcs/utils/Text.cpp

OBJS		:= $(SRCS:%.cpp=$(BUILD)/%.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -rf $(BUILD)

fclean: clean
	rm -f $(NAME)

re: fclean all

-include tests/tests.mk

.PHONY: all clean fclean re

-include $(OBJS:.o=.d)
