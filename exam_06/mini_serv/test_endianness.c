/* 
 * test_endianness.c
 *
 * Prints the raw bytes of the s_addr field for several assignments, 
 * to be able to see which one actually encodes 
 * 127.0.0.1 in network byte order.
 */
#include <stdio.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>

static	void	dump(const char *label, unsigned int v)
{
	unsigned char *b;

	b = (unsigned char *) &v;
	printf("%-40s -> bytes: %02x %02x %02x %02x\n", 
			label, b[0], b[1], b[2], b[3]);
}

int	main(void)
{
	struct sockaddr_in	addr;

	/* 1. assign the literal 0x7f000001 */
	memset(&addr, 0, sizeof(addr));
	addr.sin_addr.s_addr = 0x7f000001;
	dump("sin_addr.s_addr = 0x7f000001", addr.sin_addr.s_addr);
	/* 2. use INADDR_LOOPBACK macro */
	memset(&addr, 0, sizeof(addr));
	addr.sin_addr.s_addr = INADDR_LOOPBACK;
	dump("sin_addr.s_addr = INADDR_LOOPBACK", addr.sin_addr.s_addr);
	/* 3. use htonl */
	memset(&addr, 0, sizeof(addr));
	addr.sin_addr.s_addr = htonl(0x7f000001);
	dump("sin_addr.s_addr = htonl(0x7f000001)", addr.sin_addr.s_addr);
	/* 4. swap bytes of 0x7f000001 */
	memset(&addr, 0, sizeof(addr));
	{
		unsigned int	v;
		unsigned int	swapped;

		v = 0x7f000001;
		swapped = ((v & 0x000000FFu) << 24) |
					((v & 0x0000FF00u) <<  8) |
					((v & 0x00FF0000u) >>  8) |
					((v & 0xFF000000u) >> 24);
		addr.sin_addr.s_addr = swapped;
	}
	dump("sin_addr.s_addr = manual swap", addr.sin_addr.s_addr);
	/* What does bind() consider "127.0.0.1" in network order?
	 * On a little-endian host, network order for 127.0.0.1 means the bytes
	 * in memory are 7f 00 00 01. 
	 */
	printf("\nExpected in-memory bytes for 127.0.0.1 (network order): 7f 00 00 01\n");
	return (0);
}
