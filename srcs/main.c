#include "ft_ping.h"

bool g_exit = false;

static void sig_handler(int sig)
{
    (void)sig;
    g_exit = true;
}

static const t_argp_option argp_options[] = {
    ARGP_OPTION_INITIALIZER("count", 'c', true),
    ARGP_OPTION_INITIALIZER("debug", 'd', false),
    ARGP_OPTION_INITIALIZER("interval", 'i', true),
    ARGP_OPTION_INITIALIZER("ignore-routing", 'r', false),
    ARGP_OPTION_INITIALIZER("ttl", ARG_TTL, true),
    ARGP_OPTION_INITIALIZER("tos", 'T', true),
    ARGP_OPTION_INITIALIZER("verbose", 'v', false),
    ARGP_OPTION_INITIALIZER("timeout", 'w', true),
    ARGP_OPTION_INITIALIZER("linger", 'W', true),
    ARGP_OPTION_INITIALIZER("flood", 'f', false),
    ARGP_OPTION_INITIALIZER("preload", 'l', true),
    ARGP_OPTION_INITIALIZER("pattern", 'p', true),
    ARGP_OPTION_INITIALIZER("quiet", 'q', false),
    ARGP_OPTION_INITIALIZER("size", 's', true),
    ARGP_OPTION_INITIALIZER("help", '?', false),
    ARGP_OPTION_INITIALIZER("usage", ARG_USAGE, false),
    ARGP_OPTION_INITIALIZER("version", 'V', false),
};

static bool key_in_argp_options(int key)
{
    for (size_t i = 0; i < sizeof(argp_options) / sizeof(t_argp_option); ++i)
        if (key == argp_options[i].key)
            return true;
    return false;
}

static bool argp_key_has_value(int key)
{
    for (size_t i = 0; i < sizeof(argp_options) / sizeof(t_argp_option); ++i)
        if (key == argp_options[i].key)
            return argp_options[i].has_value;
    return false;
}

static size_t parse_number(const char *str, size_t max_value, bool allow_zero, const char *argv_0, bool *error)
{
    char *endptr;
    size_t n;

    n = strtoul(str, &endptr, 0);
    if (*endptr)
    {
        dprintf(STDERR_FILENO, "%s: invalid value (`%s' near `%s')\n", argv_0, str, endptr);
        *error = true;
        return 0;
    }

    if (n == 0 && !allow_zero)
    {
        dprintf(STDERR_FILENO, "%s: option value too small: %s\n", argv_0, str);
        *error = true;
        return 0;
    }

    if (max_value && n > max_value)
    {
        dprintf(STDERR_FILENO, "%s: option value too big: %s\n", argv_0, str);
        *error = true;
        return 0;
    }

    return n;
}

static char handle_opt(t_ping *ping, int key, const char *value)
{
    char *endptr;
    bool error = false;
    double v;

    switch (key)
    {
        case 'c':
            ping->options.count = parse_number(value, 0, true, ping->argv_0, &error);
            break;

        case 'd':
            ping->options.debug = true;
            break;

        case 'i':
            v = strtod(value, &endptr);
            if (*endptr)
            {
                dprintf(STDERR_FILENO, "%s: invalid value (`%s' near `%s')\n", ping->argv_0, value, endptr);
                return EXIT_FAILURE;
            }

            ping->options.interval = v * PING_PRECISION;
            if (!ping->is_root && ping->options.interval < PING_MIN_USER_INTERVAL)
            {
                dprintf(STDERR_FILENO, "%s: option value too small: %s\n", ping->argv_0, value);
                return EXIT_FAILURE;
            }
            ping->options.interval_flag = true;
            break;

        case 'r':
            ping->options.ignore_routing = true;
            break;

        case ARG_TTL:
            ping->options.ttl = (int)parse_number(value, 255, false, ping->argv_0, &error);
            break;

        case 'T':
            ping->options.tos = (int)parse_number(value, 255, true, ping->argv_0, &error);
            break;

        case 'v':
            ping->options.verbose = true;
            break;

        case 'w':
            ping->options.timeout = (int)parse_number(value, INT_MAX, false, ping->argv_0, &error);
            break;

        case 'W':
            ping->options.linger = (int)parse_number(value, INT_MAX, false, ping->argv_0, &error);
            break;

        case 'f':
            ping->options.flood = true;
            break;

        case 'l':
            ping->options.preload = strtoul(value, &endptr, 0);
            if (*endptr || ping->options.preload > INT_MAX)
            {
                dprintf(STDERR_FILENO, "%s: invalid preload value (%s)\n", ping->argv_0, value);
                return EXIT_FAILURE;
            }
            break;

        case 'p':
            if (!decode_pattern(ping, value))
                return EXIT_FAILURE;
            break;

        case 'q':
            ping->options.quiet = true;
            break;

        case 's':
            ping->options.size = (int)parse_number(value, PING_MAX_DATALEN, true, ping->argv_0, &error);
            break;

        case '?':
            display_help();
            return EXIT_SUCCESS;

        case ARG_USAGE:
            display_usage();
            return EXIT_SUCCESS;

        case 'V':
            display_version();
            return EXIT_SUCCESS;

        default:
            return EXIT_FAILURE;
    }

    return error ? EXIT_FAILURE : -1;
}

static char parse_args(t_ping *ping, t_host **host, int argc, char **argv)
{
    for (int i = 1; i < argc; ++i)
    {
        const char *opt = argv[i];
        if (*opt != '-' || opt[1] == '\0')
        {
            if (!add_new_host(host, argv[i]))
                return EXIT_FAILURE;
            continue;
        }

        if (opt[1] == '-')
        {
            if (strcmp(opt, "--") == 0)
                continue;

            bool found = false;
            opt += 2;
            for (int j = 0; j < (int)(sizeof(argp_options) / sizeof(t_argp_option)); ++j)
            {
                const t_argp_option *argp_option = &(argp_options[j]);
                if (strncmp(opt, argp_option->name, argp_option->name_len) != 0)
                    continue;

                char last_opt_char = opt[argp_option->name_len];
                if (last_opt_char != '\0' && last_opt_char != '=')
                    continue;

                if (argp_option->has_value)
                {
                    const char *value;
                    if (last_opt_char != '=')
                    {
                        if (i + 1 >= argc)
                        {
                            dprintf(STDERR_FILENO, "%s: option '--%s' requires an argument\n", ping->argv_0, argp_option->name);
                            display_error_help();
                            return EXIT_FAILURE;
                        }
                        value = argv[++i];
                    }
                    else
                        value = opt + argp_option->name_len + 1;

                    char exit_code = handle_opt(ping, argp_option->key, value);
                    if (exit_code >= 0)
                        return exit_code;
                }
                else
                {
                    if (last_opt_char == '=')
                    {
                        dprintf(STDERR_FILENO, "%s: option '--%s' doesn't allow an argument\n", ping->argv_0, argp_option->name);
                        display_error_help();
                        return EXIT_FAILURE;
                    }

                    char exit_code = handle_opt(ping, argp_option->key, NULL);
                    if (exit_code >= 0)
                        return exit_code;
                }

                found = true;
                break;
            }

            if (!found)
            {
                dprintf(STDERR_FILENO, "%s: unrecognized option '--%s'\n", ping->argv_0, opt);
                display_error_help();
                return EXIT_FAILURE;
            }
        }
        else
        {
            for (++opt; *opt; ++opt)
            {
                if (!key_in_argp_options(*opt))
                {
                    dprintf(STDERR_FILENO, "%s: invalid option -- '%c'\n", ping->argv_0, *opt);
                    display_error_help();
                    return EXIT_FAILURE;
                }

                const char *value = NULL;
                if (argp_key_has_value(*opt))
                {
                    if (*(opt + 1) == '\0')
                    {
                        if (i + 1 >= argc)
                        {
                            dprintf(STDERR_FILENO, "%s: option requires an argument -- '%c'\n", ping->argv_0, *opt);
                            display_error_help();
                            return EXIT_FAILURE;
                        }
                        value = argv[++i];
                    }
                    else
                        value = opt + 1;
                }

                char exit_code = handle_opt(ping, *opt, value);
                if (exit_code >= 0)
                    return exit_code;

                if (value)
                    break;
            }
        }
    }

    if (!(*host))
    {
        dprintf(STDERR_FILENO, "%s: missing host operand\n", ping->argv_0);
        display_error_help();
        return EXIT_FAILURE;
    }

    return -1;
}

static char init_ping(t_ping *ping, t_host **host, int argc, char **argv)
{
    memset(ping, 0, sizeof(t_ping));
    ping->argv_0 = argv[0];
    if (getuid() == 0)
        ping->is_root = true;
    ping->sock_fd = -1;

    ping->options.interval = 1000.0f;
    ping->options.timeout = -1;
    ping->options.linger = MAXWAIT;
    ping->options.ttl = -1;
    ping->options.tos = -1;
    ping->options.size = -1;

    char exit_code = parse_args(ping, host, argc, argv);
    if (exit_code >= 0)
        return exit_code;

    if (ping->options.interval_flag && ping->options.flood)
    {
        dprintf(STDERR_FILENO, "%s: -f and -i incompatible options\n", ping->argv_0);
        return EXIT_FAILURE;
    }

    ping->addr.sin_family = AF_INET;
    ping->addr.sin_port = 0;

    ping->sock_fd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (ping->sock_fd < 0)
    {
        perror("socket");
        return EXIT_FAILURE;
    }

    int one = 1;
    if (setsockopt(ping->sock_fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one)) < 0)
    {
        perror("setsockopt(SO_BROADCAST)");
        return EXIT_FAILURE;
    }

    if (ping->options.debug)
    {
        if (setsockopt(ping->sock_fd, SOL_SOCKET, SO_DEBUG, &one, sizeof(one)) < 0)
        {
            perror("setsockopt(SO_DEBUG)");
            return EXIT_FAILURE;
        }
    }

    if (ping->options.ignore_routing)
    {
        if (setsockopt(ping->sock_fd, SOL_SOCKET, SO_DONTROUTE, &one, sizeof(one)) < 0)
        {
            perror("setsockopt(SO_DONTROUTE)");
            return EXIT_FAILURE;
        }
    }

    if (ping->options.ttl >= 0)
    {
        if (setsockopt(ping->sock_fd, IPPROTO_IP, IP_TTL, &(ping->options.ttl), sizeof(ping->options.ttl)) < 0)
        {
            perror("setsockopt(IP_TTL)");
            return EXIT_FAILURE;
        }
    }

    if (ping->options.tos >= 0)
    {
        if (setsockopt(ping->sock_fd, IPPROTO_IP, IP_TOS, &(ping->options.tos), sizeof(ping->options.tos)) < 0)
        {
            perror("setsockopt(IP_TOS)");
            return EXIT_FAILURE;
        }
    }

    ping->pid = getpid();

    ping->payload_size = (size_t)(ping->options.size >= 0 ? ping->options.size : DEFAULT_PAYLOAD_SIZE);
    ping->packet_size = ping->payload_size + sizeof(struct icmphdr);

    ping->ping_tab_len = PING_TABLE_CHUNK_SIZE;
    ping->ping_tab = calloc(ping->ping_tab_len, sizeof(uint8_t));
    if (!ping->ping_tab)
    {
        perror("calloc");
        return EXIT_FAILURE;
    }

    ping->min_rtt = DBL_MAX;
    ping->max_rtt = DBL_MIN;
    ping->rtt_history_len = RTT_HISTORY_CHUNK_SIZE;
    ping->rtt_history = calloc(ping->rtt_history_len, sizeof(float));
    if (!ping->rtt_history)
    {
        perror("calloc");
        return EXIT_FAILURE;
    }

    return -1;
}

static bool init_host(t_ping *ping, t_host *host)
{
    struct hostent *hostent = gethostbyname(host->name);
    if (!hostent)
    {
        dprintf(STDERR_FILENO, "%s: unknown host\n", ping->argv_0);
        return false;
    }

    ping->addr.sin_addr = *(struct in_addr *)hostent->h_addr_list[0];
    strncpy(host->addr, inet_ntoa(ping->addr.sin_addr), sizeof(host->addr));
    return true;
}

int main(int argc, char **argv)
{
    t_ping ping;
    t_host *host = NULL;

    char exit_code = init_ping(&ping, &host, argc, argv);
    if (exit_code >= 0)
    {
        free_host_lst(host);
        close(ping.sock_fd);
        free(ping.ping_tab);
        free(ping.rtt_history);
        return exit_code;
    }

    signal(SIGINT, &sig_handler);
    // setbuf(stdout, NULL); // Disable buffering on stdout

    gettimeofday(&(ping.start), NULL);

    t_host *current_host = host;
    while (current_host)
    {
        if (!init_host(&ping, current_host))
        {
            free_host_lst(host);
            close(ping.sock_fd);
            free(ping.ping_tab);
            free(ping.rtt_history);
            return EXIT_FAILURE;
        }

        if (!ping_loop(&ping, current_host))
        {
            free_host_lst(host);
            close(ping.sock_fd);
            free(ping.ping_tab);
            free(ping.rtt_history);
            return EXIT_FAILURE;
        }

        current_host = current_host->next;

        if (current_host)
        {
            ping.packet_send = 0;
            ping.packet_recv = 0;
            ping.valid_packet_recv = 0;
            memset(ping.ping_tab, 0, ping.ping_tab_len * sizeof(uint8_t));
            ping.min_rtt = DBL_MAX;
            ping.max_rtt = DBL_MIN;
            memset(ping.rtt_history, 0, ping.rtt_history_len * sizeof(float));
        }
    }

    free_host_lst(host);
    close(ping.sock_fd);
    free(ping.ping_tab);
    free(ping.rtt_history);
    return EXIT_SUCCESS;
}
