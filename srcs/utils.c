#include "ft_ping.h"

bool add_new_host(t_host **lst, const char *name)
{
    t_host *new_host = malloc(sizeof(t_host));
    if (!new_host)
    {
        perror("malloc");
        return false;
    }
    new_host->name = name;
    new_host->next = NULL;

    t_host *tmp = *lst;
    if (!tmp)
        *lst = new_host;
    else
    {
        while (tmp->next)
            tmp = tmp->next;
        tmp->next = new_host;
    }
    return true;
}

void free_host_lst(t_host *host)
{
    t_host *next;
    while (host)
    {
        next = host->next;
        free(host);
        host = next;
    }
}

void set_bool(uint8_t *buffer, size_t index, bool value)
{
    size_t byte_index = index / 8;
    uint8_t bit_mask = 1 << (index % 8);

    if (value)
        buffer[byte_index] |= bit_mask;
    else
        buffer[byte_index] &= ~bit_mask;
}

bool get_bool(const uint8_t *buffer, size_t index)
{
    size_t byte_index = index / 8;
    uint8_t bit_mask = 1 << (index % 8);

    return (buffer[byte_index] & bit_mask) != 0;
}

bool realloc_chunk_tab(void **tab, size_t *len, size_t chunk_size, size_t type_size)
{
    void *new_tab = realloc(*tab, (*len + chunk_size) * type_size);
    if (!new_tab)
    {
        perror("realloc");
        return false;
    }
    memset((char *)new_tab + (*len * type_size), 0, chunk_size * type_size);
    *tab = new_tab;
    *len += chunk_size;
    return true;
}

unsigned short checksum(const void *b, int len)
{
    const unsigned short *buf = (const unsigned short *)b;
    unsigned int sum = 0;
    for (; len > 1; len -= 2)
        sum += *buf++;
    if (len == 1)
        sum += *(unsigned char *)buf;
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    return ~sum;
}

static bool is_valid_hex_char(char c)
{
    if (isdigit(c))
        return true;
    if (c >= 'a' && c <= 'f')
        return true;
    if (c >= 'A' && c <= 'F')
        return true;
    return false;
}

static uint8_t hex_to_byte(char high, char low)
{
    int h = isdigit(high) ? high - '0' : toupper(high) - 'A' + 10;
    int l = isdigit(low) ? low - '0' : toupper(low) - 'A' + 10;
    return (uint8_t)((h << 4) | l);
}

bool decode_pattern(t_ping *ping, const char *str)
{
    int     i;
    char    high;
    char    low;

    if (!*str)
    {
        ping->options.pattern[0] = 0;
        ping->options.pattern_len = 1;
        return true;
    }

    if (*str == '0' && str[1] == 'x')
        str += 2;
    if (*str == '+' || *str == '-')
        str++;

    for (i = 0; i < MAX_PATTERN && str[2 * i] && (i == 0 || str[2 * i - 1]); ++i)
    {
        high = str[2 * i];
        if (!is_valid_hex_char(high))
        {
            dprintf(STDERR_FILENO, "%s: error in pattern near %s\n", ping->argv_0, str + 2 * i);
            return false;
        }
        low = str[2 * i + 1];
        if (!low) low = '0';
        if (!is_valid_hex_char(low))
        {
            dprintf(STDERR_FILENO, "%s: error in pattern near %s\n", ping->argv_0, str + 2 * i + 1);
            return false;
        }
        ping->options.pattern[i] = hex_to_byte(high, low);
    }

    ping->options.pattern_len = i;

    return true;
}

struct timeval add_timeval(struct timeval a, struct timeval b)
{
    struct timeval result;
    result.tv_sec = a.tv_sec + b.tv_sec;
    result.tv_usec = a.tv_usec + b.tv_usec;

    if (result.tv_usec >= (long)1e6)
    {
        result.tv_sec += result.tv_usec / (long)1e6;
        result.tv_usec %= (long)1e6;
    }

    return result;
}

struct timeval subtract_timeval(struct timeval a, struct timeval b)
{
    struct timeval result;
    result.tv_sec = a.tv_sec - b.tv_sec;
    result.tv_usec = a.tv_usec - b.tv_usec;

    if (result.tv_usec < 0)
    {
        result.tv_sec -= 1;
        result.tv_usec += (long)1e6;
    }

    return result;
}

bool has_timeout(struct timeval *start_time, int timeout)
{
    struct timeval now;

    if (timeout < 0)
        return false;

    gettimeofday(&now, NULL);
    return subtract_timeval(now, *start_time).tv_sec >= timeout;
}
