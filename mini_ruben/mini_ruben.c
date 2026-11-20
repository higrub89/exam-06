#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <netinet/in.h>
#include <sys/select.h>

int		sockfd, max_fd, next_id, ids[65536];
char	*msgs[65536], rbuf[1024], wbuf[64];
fd_set	fds, rfds, wfds;

void	fatal(char *msg)
{
	write(2, msg, strlen(msg));
	exit(1);
}

void	notify(int sender, char *s)
{
	for (int fd = 0; fd <= max_fd; fd++)
		if (FD_ISSET(fd, &wfds) && fd != sender && fd != sockfd)
			send(fd, s, strlen(s), 0);
}

int	extract_message(char **buf, char **msg)
{
	char	*newbuf;
	int		i;

	*msg = 0;
	if (*buf == 0)
		return (0);
	i = 0;
	while ((*buf)[i])
	{
		if ((*buf)[i] == '\n')
		{
			newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
			if (newbuf == 0)
				fatal("Fatal error\n");
			strcpy(newbuf, *buf + i + 1);
			*msg = *buf;
			(*msg)[i + 1] = 0;
			*buf = newbuf;
			return (1);
		}
		i++;
	}
	return (0);
}

char	*str_join(char *buf, char *add)
{
	char	*newbuf;
	int		len;

	if (buf == 0)
		len = 0;
	else
		len = strlen(buf);
	newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));
	if (newbuf == 0)
		fatal("Fatal error\n");
	newbuf[0] = 0;
	if (buf != 0)
		strcat(newbuf, buf);
	free(buf);
	strcat(newbuf, add);
	return (newbuf);
}

int	main(int ac, char **av)
{
	if (ac != 2)
		fatal("Wrong number of arguments\n");

	sockfd = socket(AF_INET, SOCK_STREAM, 0);
	if (sockfd < 0)
		fatal("Fatal error\n");

	FD_ZERO(&fds);
	FD_SET(sockfd, &fds);
	max_fd = sockfd;

	struct sockaddr_in	servaddr;
	bzero(&servaddr, sizeof(servaddr));
	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = htonl(2130706433);
	servaddr.sin_port = htons(atoi(av[1]));

	if (bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr))
		|| listen(sockfd, 128))
		fatal("Fatal error\n");

	while (1)
	{
		rfds = wfds = fds;
		if (select(max_fd + 1, &rfds, &wfds, 0, 0) < 0)
			continue ;
		for (int fd = 0; fd <= max_fd; fd++)
		{
			if (!FD_ISSET(fd, &rfds))
				continue ;
			if (fd == sockfd)
			{
				int cfd = accept(sockfd, 0, 0);
				if (cfd >= 0)
				{
					max_fd = (cfd > max_fd) ? cfd : max_fd;
					ids[cfd] = next_id++;
					msgs[cfd] = 0;
					FD_SET(cfd, &fds);
					sprintf(wbuf, "server: client %d just arrived\n", ids[cfd]);
					notify(cfd, wbuf);
				}
				break ;
			}
			int n = recv(fd, rbuf, 1000, 0);
			if (n <= 0)
			{
				sprintf(wbuf, "server: client %d just left\n", ids[fd]);
				notify(fd, wbuf);
				free(msgs[fd]);
				msgs[fd] = 0;
				FD_CLR(fd, &fds);
				close(fd);
				break ;
			}
			rbuf[n] = 0;
			msgs[fd] = str_join(msgs[fd], rbuf);
			for (char *msg; extract_message(&msgs[fd], &msg); free(msg))
			{
				sprintf(wbuf, "client %d: ", ids[fd]);
				notify(fd, wbuf);
				notify(fd, msg);
			}
			break ;
		}
	}
}

//cc -Wall -Wextra -Werror mini_ruben.c -o mini_serv
//./mini_serv 8080
//en otras 3 terminales: nc 127.0.0.1 8080