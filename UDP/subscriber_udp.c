#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <winsock2.h>

#pragma comment(lib, "ws2_32.lib")

#define MAX_MSG 2048

static int parse_int(const char *s) {
    int n = 0;
    for (int i = 0; s[i]; i++) if (isdigit((unsigned char)s[i])) n = n*10 + (s[i]-'0');
    return n;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        printf("Uso: %s <broker_ip> <broker_port> <topic>\n", argv[0]);
        return 1;
    }

    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in broker;
    broker.sin_family = AF_INET;
    broker.sin_port = htons(parse_int(argv[2]));
    broker.sin_addr.S_un.S_addr = inet_addr(argv[1]);

    char subbuf[512];
    _snprintf(subbuf, sizeof(subbuf), "SUB %s\n", argv[3]);
    sendto(sock, subbuf, (int)strlen(subbuf), 0, (struct sockaddr*)&broker, sizeof(broker));

    printf("[subscriber_udp] Suscrito a '%s' en %s:%s\n", argv[3], argv[1], argv[2]);

    char buf[MAX_MSG];
    struct sockaddr_in src;
    int slen = sizeof(src);
    while (1) {
        int n = recvfrom(sock, buf, sizeof(buf)-1, 0, (struct sockaddr*)&src, &slen);
        buf[n] = '\0';
        if (strncmp(buf, "MSG ", 4) == 0) printf("[MSG] %s", buf + 4);
        else printf("%s", buf);
        fflush(stdout);
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}
