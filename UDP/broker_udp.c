/*
 * broker_udp_win.c
 * Broker UDP para publicación–suscripción (Windows / WinSock2)
 * SOLO usa: stdio.h, string.h, ctype.h, winsock2.h
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <winsock2.h>

#pragma comment(lib, "ws2_32.lib")

#define MAX_TOPICS           128
#define MAX_SUBS_PER_TOPIC   256
#define MAX_MSG             2048
#define DEFAULT_PORT        9000

typedef struct {
    struct sockaddr_in addr;
    int active;
} subscriber_t;

typedef struct {
    char topic[128];
    subscriber_t subs[MAX_SUBS_PER_TOPIC];
    int sub_count;
} topic_entry_t;

static topic_entry_t topics[MAX_TOPICS];
static int topic_count = 0;

/* parse entero decimal positivo (sin stdlib.h) */
static int parse_int(const char *s) {
    int n = 0, i = 0;
    if (!s) return 0;
    while (s[i] && isspace((unsigned char)s[i])) i++;
    while (s[i] && isdigit((unsigned char)s[i])) {
        n = n*10 + (s[i]-'0');
        i++;
    }
    return n;
}

static int find_or_create_topic(const char *topic) {
    for (int i = 0; i < topic_count; ++i) {
        if (strcmp(topics[i].topic, topic) == 0) return i;
    }
    if (topic_count >= MAX_TOPICS) return -1;
    strncpy(topics[topic_count].topic, topic, sizeof(topics[topic_count].topic)-1);
    topics[topic_count].topic[sizeof(topics[topic_count].topic)-1] = '\0';
    topics[topic_count].sub_count = 0;
    return topic_count++;
}

static int subscriber_equals(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    return (a->sin_addr.S_un.S_addr == b->sin_addr.S_un.S_addr) && (a->sin_port == b->sin_port);
}

static void add_subscriber(int tindex, const struct sockaddr_in *addr) {
    if (tindex < 0) return;
    for (int i = 0; i < topics[tindex].sub_count; ++i) {
        if (topics[tindex].subs[i].active && subscriber_equals(&topics[tindex].subs[i].addr, addr)) {
            return;
        }
    }
    if (topics[tindex].sub_count >= MAX_SUBS_PER_TOPIC) return;
    topics[tindex].subs[topics[tindex].sub_count].addr = *addr;
    topics[tindex].subs[topics[tindex].sub_count].active = 1;
    topics[tindex].sub_count++;
}

static void broadcast_to_topic(SOCKET sock, int tindex, const char *payload) {
    if (tindex < 0) return;
    for (int i = 0; i < topics[tindex].sub_count; ++i) {
        if (!topics[tindex].subs[i].active) continue;
        sendto(sock, payload, (int)strlen(payload), 0,
               (struct sockaddr*)&topics[tindex].subs[i].addr, sizeof(struct sockaddr_in));
    }
}

int main(int argc, char **argv) {
    int port = (argc >= 2) ? parse_int(argv[1]) : DEFAULT_PORT;

    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in servaddr;
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.S_un.S_addr = INADDR_ANY;
    servaddr.sin_port = htons(port);

    bind(sock, (struct sockaddr*)&servaddr, sizeof(servaddr));
    printf("[broker_udp] Escuchando UDP %d\n", port);

    char buf[MAX_MSG];
    while (1) {
        struct sockaddr_in cliaddr;
        int clen = sizeof(cliaddr);
        int n = recvfrom(sock, buf, sizeof(buf)-1, 0, (struct sockaddr*)&cliaddr, &clen);
        buf[n] = '\0';

        if (strncmp(buf, "SUB ", 4) == 0) {
            char *topic = buf + 4;
            char *nl = strpbrk(topic, "\r\n");
            if (nl) *nl = '\0';
            int tindex = find_or_create_topic(topic);
            add_subscriber(tindex, &cliaddr);
            char okmsg[256];
            _snprintf(okmsg, sizeof(okmsg), "OK SUB %s\n", topic);
            sendto(sock, okmsg, (int)strlen(okmsg), 0, (struct sockaddr*)&cliaddr, clen);
            printf("[SUB] %s:%d -> '%s'\n", inet_ntoa(cliaddr.sin_addr), ntohs(cliaddr.sin_port), topic);
        } else if (strncmp(buf, "PUB ", 4) == 0) {
            char *p = buf + 4;
            char *space = strchr(p, ' ');
            if (!space) continue;
            *space = '\0';
            char *topic = p;
            char *msg = space + 1;
            char out[MAX_MSG];
            _snprintf(out, sizeof(out), "MSG %s %s\n", topic, msg);
            int tindex = find_or_create_topic(topic);
            broadcast_to_topic(sock, tindex, out);
            printf("[PUB] topic='%s' -> reenviado\n", topic);
        }
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}
