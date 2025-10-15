#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <winsock2.h>

#pragma comment(lib, "ws2_32.lib")

#define MAX_MSG 1800
#define MAX_LINE 1600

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

    printf("[publisher_udp] Enviando a %s:%s, topic='%s'\n", argv[1], argv[2], argv[3]);

    char line[MAX_LINE], out[MAX_MSG];
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        _snprintf(out, sizeof(out), "PUB %s %s\n", argv[3], line);
        sendto(sock, out, (int)strlen(out), 0, (struct sockaddr*)&broker, sizeof(broker));
        printf("[enviado] %s\n", line);
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}
