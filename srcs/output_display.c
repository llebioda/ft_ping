#include <stdio.h>
#include <unistd.h>

void display_error_help(void)
{
    dprintf(STDERR_FILENO, "Try 'ft_ping --help' or 'ft_ping --usage' for more information.\n");
}

void display_help(void)
{
    printf("Usage: ft_ping [OPTION...] HOST ...\n\
Send ICMP ECHO_REQUEST packets to network hosts.\n\
\n\
 Options valid for all request types:\n\
\n\
  -c, --count=NUMBER         stop after sending NUMBER packets\n\
  -d, --debug                set the SO_DEBUG option\n\
  -i, --interval=NUMBER      wait NUMBER seconds between sending each packet\n\
  -r, --ignore-routing       send directly to a host on an attached network\n\
      --ttl=N                specify N as time-to-live\n\
  -T, --tos=NUM              set type of service (TOS) to NUM\n\
  -v, --verbose              verbose output\n\
  -w, --timeout=N            stop after N seconds\n\
  -W, --linger=N             number of seconds to wait for response\n\
\n\
 Options valid for --echo requests:\n\
\n\
  -f, --flood                flood ping\n\
  -l, --preload=NUMBER       send NUMBER packets as fast as possible before\n\
                             falling into normal mode of behavior\n\
  -p, --pattern=PATTERN      fill ICMP packet with given pattern (hex)\n\
  -q, --quiet                quiet output\n\
  -s, --size=NUMBER          send NUMBER data octets\n\
\n\
  -?, --help                 give this help list\n\
      --usage                give a short usage message\n\
  -V, --version              print program version\n\
\n\
Mandatory or optional arguments to long options are also mandatory or optional\n\
for any corresponding short options.\n\
\n\
Report bugs to <llebioda@student.42.fr>.\n");
}

void display_usage(void)
{
    printf("Usage: ft_ping [-dnrvfq?V] [-c NUMBER] [-i NUMBER] [-T NUM]\n\
               [-w N] [-W N] [-l NUMBER] [-p PATTERN] [-s NUMBER]\n\
               [--count=NUMBER] [--debug] [--interval=NUMBER]\n\
               [--ignore-routing] [--ttl=N] [--tos=NUM]\n\
               [--verbose] [--timeout=N] [--linger=N] [--flood]\n\
               [--preload=NUMBER] [--pattern=PATTERN] [--quiet]\n\
               [--size=NUMBER] [--help] [--usage] [--version]\n\
               HOST ...\n");
}

void display_version(void)
{
    printf("ft_ping (42) 2.0\n\
Copyright (C) 2025.\n\
License GPLv3+: GNU GPL version 3 or later <https://gnu.org/licenses/gpl.html>.\n\
This is free software: you are free to change and redistribute it.\n\
There is NO WARRANTY, to the extent permitted by law.\n\
\n\
Written by llebioda.\n");
}
