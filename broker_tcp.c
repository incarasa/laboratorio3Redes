// broker_tcp_basic.c
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <winsock2.h>

#define SERVER_PORT 8080
#define MAX_CLIENTS FD_SETSIZE
#define BUF_SIZE    4096
#define TOPIC_LEN   64

typedef enum {ROLE_UNKNOWN=0, ROLE_SUB, ROLE_PUB} Role;

typedef struct {
    SOCKET s;
    Role role;
    char sub_topic[TOPIC_LEN];  // si es SUB, su tema
    char buf[BUF_SIZE];         // acumulador de lectura
    int  blen;                  // bytes válidos en buf
} Client;

static Client clients[MAX_CLIENTS];

static void trim_crlf(char* s){
    int n = (int)strlen(s);
    while (n>0 && (s[n-1]=='\n' || s[n-1]=='\r')) s[--n]='\0';
}

static void send_line(SOCKET s, const char* line){
    // envía con '\n' al final
    char out[BUF_SIZE+4];
    _snprintf(out, sizeof(out), "%s\n", line);
    send(s, out, (int)strlen(out), 0);
}

static int find_free_slot(){
    for (int i=0;i<MAX_CLIENTS;i++) if (clients[i].s == INVALID_SOCKET) return i;
    return -1;
}

static void close_client(int i){
    if (clients[i].s != INVALID_SOCKET) {
        closesocket(clients[i].s);
        clients[i].s = INVALID_SOCKET;
        clients[i].role = ROLE_UNKNOWN;
        clients[i].blen = 0;
        clients[i].sub_topic[0] = '\0';
    }
}

int main(void){
    WSADATA wsa;  WSAStartup(MAKEWORD(2,2), &wsa);

    for (int i=0;i<MAX_CLIENTS;i++) clients[i].s = INVALID_SOCKET;

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    BOOL opt = TRUE;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(SERVER_PORT);

    if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR){
        printf("bind fallo: %d\n", WSAGetLastError()); return 1;
    }
    if (listen(listener, 16) == SOCKET_ERROR){
        printf("listen fallo: %d\n", WSAGetLastError()); return 1;
    }
    printf("Broker TCP escuchando en 0.0.0.0:%d\n", SERVER_PORT);

    fd_set readfds;

    while (1){
        FD_ZERO(&readfds);
        FD_SET(listener, &readfds);
        SOCKET maxfd = listener;

        for (int i=0;i<MAX_CLIENTS;i++){
            if (clients[i].s != INVALID_SOCKET){
                FD_SET(clients[i].s, &readfds);
                if (clients[i].s > maxfd) maxfd = clients[i].s;
            }
        }

        int ready = select((int)maxfd+1, &readfds, NULL, NULL, NULL);
        if (ready == SOCKET_ERROR){
            printf("select fallo: %d\n", WSAGetLastError()); break;
        }

        // nuevas conexiones
        if (FD_ISSET(listener, &readfds)){
            struct sockaddr_in caddr; int clen = sizeof(caddr);
            SOCKET s = accept(listener, (struct sockaddr*)&caddr, &clen);
            if (s != INVALID_SOCKET){
                int slot = find_free_slot();
                if (slot >= 0){
                    clients[slot].s = s;
                    clients[slot].role = ROLE_UNKNOWN;
                    clients[slot].blen = 0;
                    clients[slot].sub_topic[0] = '\0';
                    printf("Conexion nueva %s:%d (slot %d)\n",
                        inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port), slot);
                    send_line(s, "OK broker");
                } else {
                    send_line(s, "ERR too_many_clients");
                    closesocket(s);
                }
            }
            if (--ready <= 0) continue;
        }

        // datos de clientes
        for (int i=0;i<MAX_CLIENTS;i++){
            SOCKET s = clients[i].s;
            if (s == INVALID_SOCKET) continue;
            if (!FD_ISSET(s, &readfds)) continue;

            char tmp[1024];
            int n = recv(s, tmp, sizeof(tmp), 0);
            if (n <= 0){
                printf("Cliente %d desconectado\n", i);
                close_client(i);
                continue;
            }

            // acumular en buffer
            if (clients[i].blen + n > BUF_SIZE) {
                send_line(s, "ERR line_too_long");
                close_client(i);
                continue;
            }
            memcpy(clients[i].buf + clients[i].blen, tmp, n);
            clients[i].blen += n;

            // procesar líneas completas
            int start = 0;
            for (int k=0; k<clients[i].blen; k++){
                if (clients[i].buf[k] == '\n'){
                    int len = k - start + 1;
                    char line[BUF_SIZE];
                    memcpy(line, clients[i].buf + start, len);
                    line[len] = '\0';
                    trim_crlf(line);

                    // parseo simple: comando y resto
                    if (strncmp(line, "SUB ", 4) == 0){
                        clients[i].role = ROLE_SUB;
                        _snprintf(clients[i].sub_topic, TOPIC_LEN, "%s", line+4);
                        send_line(s, "OK sub");
                        printf("[SUB] slot %d topic=%s\n", i, clients[i].sub_topic);

                    } else if (strncmp(line, "PUB ", 4) == 0){
                        clients[i].role = ROLE_PUB;
                        // formato: PUB <topic> <mensaje...>
                        char *p = line + 4;
                        while (*p && isspace((unsigned char)*p)) p++;
                        char topic[TOPIC_LEN] = {0};
                        int t=0;
                        while (*p && !isspace((unsigned char)*p) && t < TOPIC_LEN-1){
                            topic[t++] = *p++;
                        }
                        topic[t] = '\0';
                        while (*p && isspace((unsigned char)*p)) p++; // ahora p apunta al mensaje
                        if (topic[0] == '\0' || *p == '\0'){
                            send_line(s, "ERR pub_format");
                        } else {
                            // reenviar a todos los SUB del mismo topic
                            char msgline[BUF_SIZE];
                            _snprintf(msgline, sizeof(msgline), "MSG %s %s", topic, p);
                            for (int j=0;j<MAX_CLIENTS;j++){
                                if (clients[j].s != INVALID_SOCKET &&
                                    clients[j].role == ROLE_SUB &&
                                    strncmp(clients[j].sub_topic, topic, TOPIC_LEN)==0){
                                    send_line(clients[j].s, msgline);
                                }
                            }
                            send_line(s, "OK pub");
                            printf("[PUB] topic=%s msg=%s\n", topic, p);
                        }

                    } else if (strcmp(line, "PING") == 0){
                        send_line(s, "PONG");

                    } else {
                        send_line(s, "ERR unknown_cmd");
                    }

                    start = k + 1; // siguiente posible inicio de línea
                }
            }

            // compactar el buffer (dejar solo lo no procesado)
            if (start > 0){
                int rem = clients[i].blen - start;
                memmove(clients[i].buf, clients[i].buf + start, rem);
                clients[i].blen = rem;
            }
        }
    }

    for (int i=0;i<MAX_CLIENTS;i++) close_client(i);
    closesocket(listener);
    WSACleanup();
    return 0;
}