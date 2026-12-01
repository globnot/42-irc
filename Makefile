# Colors
RED			= \033[0;31m
GREEN		= \033[0;32m
YELLOW		= \033[0;33m
BLUE		= \033[0;34m
MAGENTA		= \033[0;35m
CYAN		= \033[0;36m
RESET		= \033[0m

# Project
NAME		= ircserv
CC			= c++
CFLAGS		= -Wall -Wextra -Werror -std=c++98 -MMD -MP -Iinclude

# Directories
OBJ_DIR		= objs

# Sources
SRCS		= 	src/main.cpp \
				src/server/Server.cpp \
				src/core/Client.cpp \
				src/core/Channel.cpp \
				src/commands/Command.cpp \
				src/commands/Pass.cpp \
				src/commands/Nick.cpp \
				src/commands/User.cpp \
				src/commands/Ping.cpp \
				src/commands/Join.cpp \
				src/commands/Privmsg.cpp \
				src/commands/Topic.cpp \
				src/commands/Kick.cpp \
				src/commands/Quit.cpp \
				src/commands/Invite.cpp \
				src/commands/Mode.cpp \
				src/commands/Part.cpp

# Objects
OBJS		= $(SRCS:%.cpp=$(OBJ_DIR)/%.o)

# Rules
all: $(NAME)

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -c $< -o $@
	@printf "$(GREEN)✓$(RESET) Compiled: $(CYAN)$<$(RESET)\n"

$(NAME): $(OBJS)
	@$(CC) $(CFLAGS) $(OBJS) -o $(NAME)
	@printf "$(GREEN)==========================================$(RESET)\n"
	@printf "$(GREEN)✓ $(NAME) created successfully!$(RESET)\n"
	@printf "$(GREEN)==========================================$(RESET)\n"

clean:
	@rm -rf $(OBJ_DIR)
	@printf "$(YELLOW)✓ Object files removed$(RESET)\n"

fclean: clean
	@rm -f $(NAME)
	@printf "$(YELLOW)✓ $(NAME) removed$(RESET)\n"

re: fclean all

.PHONY: all clean fclean re

-include $(OBJS:.o=.d)
