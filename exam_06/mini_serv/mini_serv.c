#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/types.h>
#include <arpa/inet.h>

const char	*MSG_WRONG_ARGS = "Wrong number of arguments\n";
const char	*MSG_FATAL = "Fatal error\n";
const char	*MSG_CLIENT_ARRIVED = "server: client %d just arrived\n";
const char	*MSG_CLIENT_LEFT = "server: client %d just left\n";
const char	*MSG_PREFIX = "client %d: ";

typedef struct s_client
{
	int		id;
	int		fd;
	char	*buffer;
	size_t	length;
	size_t	cap;
}	t_client;

void	clear_resources(t_client *clients)
{
	int	i;

	if (!clients)
		return;
	i = 0;
	while (i < FD_SETSIZE)
	{
		if (clients[i].fd == 0)
		{
			i ++;
			continue;
		}
		if (clients[i].buffer)
			free(clients[i].buffer);
		close(clients[i].fd);
		i ++;
	}
}

void	fail(const char *message)
{
	write(2, message, strlen(message));
	exit(1);
}

void	send_all(char *msg, int nfds, fd_set *all_fds, int sender)
{
	int	client_fd;

	client_fd = 0;
	while (client_fd <= nfds)
	{
		if (FD_ISSET(client_fd, all_fds) && client_fd != sender)
			send(client_fd, msg, strlen(msg), MSG_NOSIGNAL);
		client_fd ++;
	}
}

/**
 * # manual
 *
 * see "man 3 socket"
 *
 * see "man 7 address_families" for values of "domain" argument of socket()
 *
 * see "man 3type sockaddr"
 *
 * see "man 3type sockaddr_in"
 *
 * see "man 7 ip"
 *
 * see "man 2 fd_set"
 *
 * see "man 3 pselect"
 *
 * # sockets
 *
 * The socket API is generic, it can create sockets of different types 
 * (IPv4, IPv6, UNIX-domain...), but bind() and accept() need to receive 
 * address information whose layout differs per family (an IPv6 address 
 * is 16 bytes, an IPv4 address is 4 bytes, a UNIX path is a string...).
 *
 * So the socket API of the kernel has:
 *
 * - A generic type "struct sockaddr" whose address is passed as a pointer 
 *   to bind() and accept()
 *
 * - Family-specific structs that are meant to be filled, like 
 *   "struct sockaddr_in" which is for IPv4, whose pointer is then 
 *   casted to "struct sockaddr *" before being passed to bind() and accept()
 */
int	main(int argc, char **argv)
{
	struct sockaddr_in	address;
	t_client			clients[FD_SETSIZE];
	ssize_t				bytes;
	size_t				*length;
	size_t				*cap;
	fd_set				all_fds;
	fd_set				read_fds;
	char				**buffer;
	char				*tmp;
	char				read_buffer[8192];
	char				write_buffer[8192];
	int					listen_fd;
	int					service;
	int					result;
	int					nfds;
	int					current_fd;
	int					client_fd;
	int					client_id;
	int					i;

	if (argc != 2)
		fail(MSG_WRONG_ARGS);
	service = atoi(argv[1]);
	listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_fd < 0)
		fail(MSG_FATAL);
	memset(&address, 0, sizeof(address));
	memset(clients, 0, sizeof(clients));
	memset(read_buffer, 0, sizeof(read_buffer));
	memset(write_buffer, 0, sizeof(write_buffer));
	address.sin_family = AF_INET;
	address.sin_port = htons(service);
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	result = bind(listen_fd, (struct sockaddr *) &address, sizeof(address));
	if (result != 0)
		fail(MSG_FATAL);
	result = listen(listen_fd, SOMAXCONN);
	if (result != 0)
		fail(MSG_FATAL);
	FD_ZERO(&all_fds);
	FD_SET(listen_fd, &all_fds);
	nfds = listen_fd;
	client_id = 0;
	while (1)
	{
		read_fds = all_fds;
		result = select(nfds + 1, &read_fds, NULL, NULL, NULL);
		if (result < 0)
			continue;
		current_fd = 0;
		while (current_fd <= nfds)
		{
			if (!FD_ISSET(current_fd, &read_fds))
			{
				current_fd ++;
				continue;
			}
			if (current_fd == listen_fd)
			{
				client_fd = accept(listen_fd, NULL, NULL);
				if (client_fd < 0)
				{
					current_fd ++;
					continue;
				}
				if (client_fd > nfds)
					nfds = client_fd;
				memset(&clients[client_fd], 0, sizeof(t_client));
				clients[client_fd].id = client_id;
				clients[client_fd].fd = client_fd;
				FD_SET(client_fd, &all_fds);
				sprintf(write_buffer, MSG_CLIENT_ARRIVED, client_id);
				send_all(write_buffer, nfds, &all_fds, client_fd);
				client_id ++;
				current_fd ++;
				continue;
			}
			bytes = recv(current_fd, read_buffer, sizeof(read_buffer), 0);
			if (bytes <= 0)
			{
				sprintf(write_buffer, MSG_CLIENT_LEFT, clients[current_fd].id);
				send_all(write_buffer, nfds, &all_fds, current_fd);
				if (clients[current_fd].buffer)
					free(clients[current_fd].buffer);
				memset(&clients[current_fd], 0, sizeof(t_client));
				FD_CLR(current_fd, &all_fds);
				close(current_fd);
				if (current_fd == nfds)
				{
					while (nfds > 0 && !FD_ISSET(nfds, &all_fds))
						nfds --;
				}
				current_fd ++;
				continue;
			}
			buffer = &clients[current_fd].buffer;
			length = &clients[current_fd].length;
			cap = &clients[current_fd].cap;
			i = 0;
			while (i < bytes)
			{
				if (*cap == 0)
				{
					*buffer = calloc(8192, sizeof(char));
					if (!*buffer)
					{
						clear_resources(clients);
						fail(MSG_FATAL);
					}
					*length = sprintf(*buffer, MSG_PREFIX, clients[current_fd].id);
					*cap = 8192;
				}
				if (*length >= *cap - 2)
				{
					tmp = realloc(*buffer, *cap * 2);
					if (!tmp)
					{
						clear_resources(clients);
						fail(MSG_FATAL);
					}
					*buffer = tmp;
					*cap *= 2;
				}
				(*buffer)[*length] = read_buffer[i];
				(*length) ++;
				if (read_buffer[i] == '\n')
				{
					(*buffer)[*length] = '\0';
					send_all(*buffer, nfds, &all_fds, current_fd);
					*length = sprintf(*buffer, MSG_PREFIX, clients[current_fd].id);
				}
				i ++;
			}
			current_fd ++;
		}
	}
	return (EXIT_SUCCESS);
}
