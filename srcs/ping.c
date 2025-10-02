#include "ft_ping.h"

struct icmp_code_description
{
    int         type;
    int         code;
    const char  *desc;
} icmp_code_description[] = {
    {ICMP_DEST_UNREACH, ICMP_NET_UNREACH, "Destination Net Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_HOST_UNREACH, "Destination Host Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_PROT_UNREACH, "Destination Protocol Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_PORT_UNREACH, "Destination Port Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_FRAG_NEEDED, "Fragmentation needed and DF set"},
    {ICMP_DEST_UNREACH, ICMP_SR_FAILED, "Source Route Failed"},
    {ICMP_DEST_UNREACH, ICMP_NET_UNKNOWN, "Network Unknown"},
    {ICMP_DEST_UNREACH, ICMP_HOST_UNKNOWN, "Host Unknown"},
    {ICMP_DEST_UNREACH, ICMP_HOST_ISOLATED, "Host Isolated"},
    {ICMP_DEST_UNREACH, ICMP_NET_UNR_TOS, "Destination Network Unreachable At This TOS"},
    {ICMP_DEST_UNREACH, ICMP_HOST_UNR_TOS, "Destination Host Unreachable At This TOS"},
    {ICMP_DEST_UNREACH, ICMP_PKT_FILTERED, "Packet Filtered"},
    {ICMP_DEST_UNREACH, ICMP_PREC_VIOLATION, "Precedence Violation"},
    {ICMP_DEST_UNREACH, ICMP_PREC_CUTOFF, "Precedence Cutoff"},
    {ICMP_REDIRECT, ICMP_REDIR_NET, "Redirect Network"},
    {ICMP_REDIRECT, ICMP_REDIR_HOST, "Redirect Host"},
    {ICMP_REDIRECT, ICMP_REDIR_NETTOS, "Redirect Type of Service and Network"},
    {ICMP_REDIRECT, ICMP_REDIR_HOSTTOS, "Redirect Type of Service and Host"},
    {ICMP_TIME_EXCEEDED, ICMP_EXC_TTL, "Time to live exceeded"},
    {ICMP_TIME_EXCEEDED, ICMP_EXC_FRAGTIME, "Frag reassembly time exceeded"}
};

static const char *get_icmp_description(int type, int code)
{
    static char buffer[32];
    for (size_t i = 0; i < sizeof(icmp_code_description) / sizeof(struct icmp_code_description); ++i)
        if (icmp_code_description[i].type == type && icmp_code_description[i].code == code)
            return icmp_code_description[i].desc;
    snprintf(buffer, sizeof(buffer), "Unknown Code: %d (type: %d)", code, type);
    return buffer;
}

static bool send_ping(t_ping *ping, size_t sequence)
{
    char packet[ping->packet_size];
    struct icmphdr *icmp = (struct icmphdr *)packet;
    char *payload = packet + sizeof(struct icmphdr);
    memset(packet, 0, ping->packet_size);

    while ((uint16_t)sequence >= ping->ping_tab_len)
    {
        if (!realloc_chunk_tab((void **)&ping->ping_tab, &ping->ping_tab_len, PING_TABLE_CHUNK_SIZE, sizeof(uint8_t)))
            return false;
    }

    while (sequence >= ping->rtt_history_len)
    {
        if (!realloc_chunk_tab((void **)&ping->rtt_history, &ping->rtt_history_len, RTT_HISTORY_CHUNK_SIZE, sizeof(float)))
            return false;
    }

    set_bool(ping->ping_tab, (uint16_t)sequence, false);

    icmp->type = ICMP_ECHO;
    icmp->code = 0;
    icmp->un.echo.id = (uint16_t)ping->pid;
    icmp->un.echo.sequence = (uint16_t)sequence;

    if (ping->options.pattern_len == 0)
        memset(payload, 0xAA, ping->payload_size);
    else
    {
        for (size_t i = 0; i < ping->payload_size; ++i)
            payload[i] = ping->options.pattern[i % ping->options.pattern_len];
    }

    struct timeval tv;
    if (ping->payload_size >= sizeof(tv))
    {
        gettimeofday(&tv, NULL);
        memcpy(packet + sizeof(struct icmphdr), &tv, sizeof(tv));
    }
    icmp->checksum = checksum(packet, ping->packet_size);

    if (sendto(ping->sock_fd, packet, ping->packet_size, 0, (struct sockaddr *)&(ping->addr), sizeof(t_sockaddr_in)) <= 0)
    {
        dprintf(STDERR_FILENO, "%s: sending packet: %s\n", ping->argv_0, strerror(errno));
        return false;
    }

    ping->packet_send++;
    return true;
}

static void print_iphdr_dump(const struct iphdr *ip, const struct icmphdr *icmp)
{
    unsigned char *raw = (unsigned char *)ip;
    printf("IP Hdr Dump:\n ");
    for (size_t i = 0; i < sizeof(struct iphdr); ++i)
    {
        printf("%02x", raw[i]);
        if ((i + 1) % 2 == 0) printf(" ");
    }
    printf("\n");

    printf("Vr HL TOS  Len   ID Flg  off TTL Pro  cks      Src      Dst     Data\n");
    printf(" %d  %d  %02x %04x %04x   %d %04x  %02x  %02x %04x ",
        ip->version,
        ip->ihl,
        ip->tos,
        ntohs(ip->tot_len),
        ntohs(ip->id),
        (ntohs(ip->frag_off) & 0xE000) >> 13, // Flags
        ntohs(ip->frag_off) & 0x1FFF,         // Fragment offset
        ip->ttl,
        ip->protocol,
        ntohs(ip->check)
    );

    char src[18];
    struct in_addr addr;

    addr.s_addr = ip->saddr;
    strncpy(src, inet_ntoa(addr), sizeof(src));
    addr.s_addr = ip->daddr;

    printf("%s  %s\n", src, inet_ntoa(addr));

    if (icmp)
    {
        printf("ICMP: type %d, code %d, size %d, id 0x%04x, seq 0x%04x\n",
            icmp->type,
            icmp->code,
            ntohs(ip->tot_len) - ip->ihl * 4,
            icmp->un.echo.id,
            icmp->un.echo.sequence
        );
    }
}

static bool recv_ping(t_ping *ping, const t_host *host)
{
    char recvbuf[ping->packet_size + 60];
    ssize_t bytes_received;
    struct in_addr src_addr;

    struct iphdr *ip;
    int ip_header_len;
    struct icmphdr *icmp_reply;
    uint16_t sequence;
    bool is_dup;

    socklen_t len = sizeof(t_sockaddr_in);
    bytes_received = recvfrom(ping->sock_fd, recvbuf, ping->packet_size + 60, 0, (struct sockaddr *)&(ping->addr), &len);
    if (bytes_received <= 0)
    {
        perror("recvfrom");
        return true;
    }

    struct timeval start, end;
    gettimeofday(&end, NULL);

    ip = (struct iphdr *)recvbuf;
    ip_header_len = ip->ihl * 4;
    if ((size_t)bytes_received < ip_header_len + sizeof(struct icmphdr))
    {
        dprintf(STDERR_FILENO, "packet too short (%zu bytes) from %s\n", bytes_received, host->addr);
        return true;
    }
    src_addr.s_addr = ip->saddr;

    icmp_reply = (struct icmphdr *)(recvbuf + ip_header_len);

    unsigned short recv_cksum = icmp_reply->checksum;
    icmp_reply->checksum = 0;
    icmp_reply->checksum = checksum((unsigned char *)icmp_reply, bytes_received - ip_header_len);
    if (recv_cksum != icmp_reply->checksum)
    {
        dprintf(STDERR_FILENO, "checksum mismatch %s from (got 0x%04x, expected 0x%04x)\n", inet_ntoa(src_addr), recv_cksum, icmp_reply->checksum);
        return true;
    }

    if (icmp_reply->type == ICMP_ECHO)
        return true;

    if (icmp_reply->type != ICMP_ECHOREPLY)
    {
        ping->packet_recv++;
        printf("%zu bytes from %s: %s\n", bytes_received - ip_header_len, inet_ntoa(src_addr), get_icmp_description(icmp_reply->type, icmp_reply->code));

        if (ping->options.verbose)
        {
            struct iphdr *inner_ip;
            int inner_ip_header_len;
            struct icmphdr *inner_icmp;

            switch (icmp_reply->type)
            {
                case ICMP_DEST_UNREACH:
                case ICMP_TIME_EXCEEDED:
                case ICMP_PARAMETERPROB:
                    if ((size_t)bytes_received >= ip_header_len + sizeof(struct icmphdr) + sizeof(struct iphdr))
                    {
                        inner_ip = (struct iphdr *)((char *)icmp_reply + sizeof(struct icmphdr));
                        inner_ip_header_len = inner_ip->ihl * 4;
                        if ((size_t)bytes_received >= ip_header_len + sizeof(struct icmphdr) + inner_ip_header_len + sizeof(struct icmphdr))
                        {
                            inner_icmp = (struct icmphdr *)((char *)inner_ip + inner_ip_header_len);
                            print_iphdr_dump(inner_ip, inner_icmp);
                        }
                    }
                    break;

                default:
                    print_iphdr_dump(ip, icmp_reply);
                    break;
            }
        }
        return true;
    }

    if (icmp_reply->un.echo.id != (uint16_t)ping->pid)
        return true;

    sequence = icmp_reply->un.echo.sequence;

    is_dup = get_bool(ping->ping_tab, sequence);
    if (!is_dup)
        set_bool(ping->ping_tab, sequence, true);

    double rtt = -1.0;
    if (ping->payload_size >= sizeof(start))
    {
        memcpy(&start, (char *)icmp_reply + sizeof(struct icmphdr), sizeof(start));

        rtt = (end.tv_sec - start.tv_sec) * 1000.0
                + (end.tv_usec - start.tv_usec) / 1000.0;

        ping->rtt_history[sequence] = (float)rtt;

        ping->total_rtt += rtt;
        if (rtt < ping->min_rtt) ping->min_rtt = rtt;
        if (rtt > ping->max_rtt) ping->max_rtt = rtt;
    }

    if (!ping->options.quiet)
    {
        if (ping->options.flood)
            putchar('\b');
        else
        {
            printf("%zu bytes from %s: ", bytes_received - ip_header_len, inet_ntoa(src_addr));
            printf("icmp_seq=%d ttl=%d", sequence, ip->ttl);
            if (rtt >= 0.0)
                printf(" time=%.3f ms", rtt);
            if (is_dup)
                printf(" (DUP!)");
            printf("\n");
        }
    }

    ping->packet_recv++;
    ping->valid_packet_recv++;

    return true;
}

bool ping_loop(t_ping *ping, const t_host *host)
{
    printf("PING %s (%s): %zu data bytes", host->name, host->addr, ping->payload_size);
    if (ping->options.verbose)
        printf(", id 0x%04x = %u", ping->pid, ping->pid);
    printf("\n");

    size_t sequence = 0;

    fd_set readfds;
    int fdmax = ping->sock_fd + 1;
    struct timeval resp_time;
    struct timeval last, interval, now;
    bool finishing = false;

    for (size_t i = 0; i < ping->options.preload; ++i)
    {
        if (!send_ping(ping, sequence++))
            return false;
    }

    if (ping->options.flood)
    {
        interval.tv_sec = 0;
        interval.tv_usec = 1e4;
    }
    else
    {
        interval.tv_sec = (long)(ping->options.interval / PING_PRECISION);
        interval.tv_usec = (long)(((long)ping->options.interval % PING_PRECISION) * (1e6 / PING_PRECISION));
    }

    gettimeofday(&last, NULL);
    if (!send_ping(ping, sequence++))
        return false;

    while (!g_exit)
    {
        FD_ZERO(&readfds);
        FD_SET(ping->sock_fd, &readfds);

        gettimeofday(&now, NULL);
        resp_time = subtract_timeval(add_timeval(last, interval), now);

        if (resp_time.tv_sec < 0 || (resp_time.tv_sec == 0 && resp_time.tv_usec < 0))
            resp_time.tv_sec = resp_time.tv_usec = 0;

        int ret = select(fdmax, &readfds, NULL, NULL, &resp_time);
        if (ret < 0)
        {
            if (errno == EINTR)
                continue;
            dprintf(STDERR_FILENO, "%s: select failed: %s\n", ping->argv_0, strerror(errno));
            break;
        }
        else if (ret == 1)
        {
            if (!recv_ping(ping, host))
                return false;
            if (has_timeout(&(ping->start), ping->options.timeout))
                break;
            if (ping->options.count != 0 && ping->packet_recv >= ping->options.count)
                break;
        }
        else
        {
            if (ping->options.count == 0 || sequence < ping->options.count)
            {
                if (!send_ping(ping, sequence++))
                    return false;
                if (!ping->options.quiet && ping->options.flood)
                    putchar('.');
                if (has_timeout(&(ping->start), ping->options.timeout))
                    break;
            }
            else if (finishing)
                break;
            else
            {
                finishing = true;
                interval.tv_sec = ping->options.linger;
            }

            gettimeofday(&last, NULL);
        }
    }

    printf("--- %s ping statistics ---\n", host->name);
    printf("%zu packets transmitted, %zu packets received, %.0f%% packet loss\n",
        ping->packet_send, ping->valid_packet_recv,
        (1.0 - ((double)ping->valid_packet_recv / (double)ping->packet_send)) * 100.0);

    if (ping->total_rtt > 0)
    {
        double avg = ping->total_rtt / (double)ping->valid_packet_recv;
        double sum_sq = 0.0;
        for (size_t i = 0; i < ping->packet_send; ++i)
        {
            if (ping->rtt_history[i] > 0.0f)
            {
                double diff = ping->rtt_history[i] - avg;
                sum_sq += diff * diff;
            }
        }
        double stddev = sqrt(sum_sq / ping->valid_packet_recv);
        printf("round-trip min/avg/max/stddev = %.3f/%.3f/%.3f/%.3f ms\n",
            ping->min_rtt, avg, ping->max_rtt, stddev);
    }

    return true;
}
