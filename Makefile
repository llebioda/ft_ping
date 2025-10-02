CC = cc
CFLAGS = -Wall -Wextra -Werror

SRCFILES =	main.c \
			output_display.c \
			ping.c \
			utils.c

SRCDIR = ./srcs/
SRCS = $(addprefix $(SRCDIR), $(SRCFILES))
OBJDIR = ./build/
OBJS = $(addprefix $(OBJDIR), $(notdir $(SRCFILES:.c=.o)))
DEPS = $(OBJS:.o=.d)

HEADERDIR = ./includes/
INCLUDES = -I $(HEADERDIR)

LIBS = -lm

NAME = ft_ping

all: $(NAME)

$(NAME): $(OBJS)
	$(CC) $(CFLAGS) -o $(NAME) $(OBJS) $(LIBS)

$(OBJDIR)%.o: $(SRCDIR)%.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

$(OBJDIR):
	@mkdir -p $(OBJDIR)

clean:
	rm -f $(OBJS) $(DEPS)

fclean: clean
	rm -f $(NAME)

re: fclean
	$(MAKE) --no-print-directory all

-include $(DEPS)

.PHONY: all clean fclean re