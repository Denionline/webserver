# **************************************************************************** #
#                                    Colors                                    #
# **************************************************************************** #

C_STD			= \033[0;39m
C_GRAY			= \033[0;90m
C_RED			= \033[0;91m
C_GREEN			= \033[0;92m
C_YELLOW		= \033[0;93m
C_BLUE			= \033[0;94m
C_MAGENTA		= \033[0;95m
C_CYAN			= \033[0;96m
C_WHITE			= \033[0;97m

# **************************************************************************** #
#                                    Names                                     #
# **************************************************************************** #

NAME				= webserv

# **************************************************************************** #
#                                    Path's                                    #
# **************************************************************************** #

BUILD_PATH			= .build/

IPATH				+= include/
IPATH				+= include/cgi/
IPATH				+= include/config/
IPATH				+= include/core/
IPATH				+= include/http/
IPATH				+= include/routing/
IPATH				+= include/utils/

VPATH				+= .
VPATH				+= src/
VPATH				+= src/cgi/
VPATH				+= src/config/
VPATH				+= src/core/
VPATH				+= src/http/
VPATH				+= src/routing/
VPATH				+= src/utils/

VPATH				+= cgi-bin/
VPATH				+= conf/
VPATH				+= tests/
VPATH				+= uploads/
VPATH				+= www/

# **************************************************************************** #
#                                    Files                                     #
# **************************************************************************** #

M					+= main
#Main
FILES				+= $(M)
#Core
FILES				+= Socket
FILES				+= Server
FILES				+= EventLoop
FILES				+= Connection
#Config
FILES				+= ConfigParser
FILES				+= ConfigTokenizer
FILES				+= ConfigValidator
# Http
FILES				+= HttpParser
FILES				+= HttpRequest
FILES				+= HttpResponse
FILES				+= HttpHandler
#CGI
FILES				+= CgiHandler
#Utils
FILES				+= SignalHandler

SRCS				= $(addprefix ./, $(addsuffix .cpp, $(FILES)))
OBJS				= $(addprefix $(BUILD_PATH), $(addsuffix .o, $(FILES)))
DEPS				= $(addprefix $(BUILD_PATH), $(addsuffix .d, $(FILES)))

# **************************************************************************** #
#                                  Compiler                                    #
# **************************************************************************** #

VERSION				= -std=c++98
CC					= c++ $(VERSION)
CFLAGS				= -Wall -Wextra -Werror
IFLAGS				= -MMD $(addprefix -I,$(IPATH))
MAKE				= make --no-print-directory
RM					= rm -rf

# **************************************************************************** #
#                                    Comands                                   #
# **************************************************************************** #

all: $(NAME)

$(NAME): $(BUILD_PATH) $(OBJS)
	@$(CC) $(CFLAGS) $(OBJS) -no-pie -o $(NAME)
	@printf "\r$(C_YELLOW)[%s] Files compiled $(C_STD)%-30s\n" $$(echo $(OBJS) | wc -w) " "
	@printf "$(C_MAGENTA)✔ Build finished: $(NAME)$(C_STD)\n"

$(BUILD_PATH)%.o: %.cpp
	@$(CC) $(CFLAGS) $(IFLAGS) -c $< -o $@
	@printf "\r$(C_YELLOW)[CC] %-60s$(C_STD)" "$<"

$(BUILD_PATH):
	@mkdir -p $(BUILD_PATH)

-include $(DEPS)

clean:
	@$(RM) $(BUILD_PATH)

fclean: clean
	@$(RM) $(NAME)

re: fclean all

folders:
	@mkdir -p YoupiBanane/nop YoupiBanane/Yeah post_body_uploads
	@touch YoupiBanane/youpi.bad_extension YoupiBanane/youpi.bla
	@touch YoupiBanane/nop/youpi.bad_extension YoupiBanane/nop/other.pouic
	@touch YoupiBanane/Yeah/not_happy.bad_extension