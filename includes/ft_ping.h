#ifndef FT_PING_H
# define FT_PING_H

# include <arpa/inet.h>
# include <ctype.h>
# include <errno.h>
# include <float.h>
# include <limits.h>
# include <math.h>
# include <netdb.h>
# include <netinet/ip.h>
# include <netinet/ip_icmp.h>
# include <stdio.h>
# include <stdbool.h>
# include <stdlib.h>
# include <signal.h>
# include <string.h>
# include <sys/socket.h>
# include <sys/time.h>
# include <unistd.h>

# define PING_MAX_DATALEN (65535 - sizeof(struct icmphdr))
# define PING_PRECISION 1000 // Millisecond precision
# define PING_MIN_USER_INTERVAL (200000/PING_PRECISION)
# define MAXWAIT 10 // Max seconds to wait for response

# define DEFAULT_PAYLOAD_SIZE 64 - sizeof(struct icmphdr)
# define MAX_PATTERN 16

# define PING_TABLE_CHUNK_SIZE 32
# define RTT_HISTORY_CHUNK_SIZE 256

typedef struct sockaddr_in t_sockaddr_in;

// Define keys for long options that do not have short counterparts.
enum
{
    ARG_USAGE = 256,
    ARG_TTL,
};

typedef struct s_argp_option
{
  const char    *name;
  unsigned char name_len;
  int           key;
  bool          has_value;
}   t_argp_option;

# define ARGP_OPTION_INITIALIZER(name, key, has_value) {name, sizeof(name) - 1, key, has_value}

typedef struct s_options
{
    size_t  count;          // -c, --count=NUMBER ; stop after sending NUMBER packets
    bool    debug;          // -d, --debug ; set the SO_DEBUG option
    float   interval;       // -i, --interval=NUMBER ; wait NUMBER seconds between sending each packet
    bool    interval_flag;
    bool    ignore_routing; // -r, --ignore-routing ; send directly to a host on an attached network
    int     ttl;            // --ttl=N ; specify N as time-to-live (0-255)
    int     tos;            // -T, --tos=NUM ; set type of service (TOS) to NUM
    bool    verbose;        // -v, --verbose ; verbose output
    int     timeout;        // -w, --timeout=N ; stop after N seconds
    int     linger;         // -W, --linger=N ; number of seconds to wait for response
    bool    flood;          // -f, --flood ; flood ping (root only)
    size_t  preload;        // -l, --preload=NUMBER ; send NUMBER packets as fast as possible before falling into normal mode of behavior (root only)
    uint8_t pattern[MAX_PATTERN];
    size_t  pattern_len;    // -p, --pattern=PATTERN ; fill ICMP packet with given pattern (hex)
    bool    quiet;          // -q, --quiet ; quiet output
    int     size;           // -s, --size=NUMBER ; send NUMBER data octets
}   t_options;

typedef struct s_host
{
    const char      *name;
    char            addr[16];
    struct s_host   *next;
}   t_host;

typedef struct s_ping
{
    const char      *argv_0;
    t_sockaddr_in   addr;
    int             sock_fd;
    int             pid;
    bool            is_root;
    t_options       options;
    size_t          payload_size;
    size_t          packet_size;
    struct timeval  start;
    size_t          packet_send;
    size_t          packet_recv;
    size_t          valid_packet_recv;
    uint8_t         *ping_tab;
    size_t          ping_tab_len;
    double          min_rtt;
    double          max_rtt;
    double          total_rtt;
    float           *rtt_history;
    size_t          rtt_history_len;
}   t_ping;

extern bool g_exit;

void display_error_help(void);
void display_help(void);
void display_usage(void);
void display_version(void);

bool ping_loop(t_ping *ping, const t_host *host);

bool add_new_host(t_host **lst, const char *name);
void free_host_lst(t_host *host);

void set_bool(uint8_t *buffer, size_t index, bool value);
bool get_bool(const uint8_t *buffer, size_t index);

bool realloc_chunk_tab(void **tab, size_t *len, size_t chunk_size, size_t type_size);
unsigned short checksum(const void *b, int len);
bool decode_pattern(t_ping *ping, const char *str);

struct timeval add_timeval(struct timeval a, struct timeval b);
struct timeval subtract_timeval(struct timeval a, struct timeval b);
bool has_timeout(struct timeval *start_time, int timeout);

#endif