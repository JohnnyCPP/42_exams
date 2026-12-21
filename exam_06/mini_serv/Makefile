NAME	= mini_serv

SOURCES	= mini_serv.c

CFLAGS	= -Wall -Wextra -Werror


${NAME}:
	cc ${CFLAGS} ${SOURCES} -o ${NAME}

all: ${NAME}

clean:
	rm -f ${NAME}

fclean: clean

re: fclean all


.PHONY: all clean fclean re
