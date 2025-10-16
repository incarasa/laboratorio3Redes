#include <stdio.h>
#include <string.h>
#include <winsock2.h>

#define SERVER_IP   "127.0.0.1"
#define SERVER_PORT 8080
#define BUFFER_SIZE 2048
#define TOPIC       "A_vs_B"   // se puede cambiar al tema que se desee

int main() {
    WSADATA wsa;
    SOCKET sock = INVALID_SOCKET;
    struct sockaddr_in server;
    char line[BUFFER_SIZE];
    char out[BUFFER_SIZE];
    char recvbuf[BUFFER_SIZE];
    int recvlen;

    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        printf("WSAStartup fallo: %d\n", WSAGetLastError());
        return 1;
    }

    sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        printf("socket fallo: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_port   = htons(SERVER_PORT);
    server.sin_addr.s_addr = inet_addr(SERVER_IP);

    if (connect(sock, (struct sockaddr*)&server, sizeof(server)) == SOCKET_ERROR) {
        printf("connect fallo: %d\n", WSAGetLastError());
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    printf("Publisher conectado. Escribe eventos y ENTER.\n");
    printf("Comandos: QUIT (salir)\n\n");

    // bucle interactivo: cada línea escrita se manda como PUB <TOPIC> <mensaje>\n
    while (1) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) break;      // EOF
        // quitar \r\n final si existe
        size_t n = strlen(line);
        while (n && (line[n-1]=='\n' || line[n-1]=='\r')) line[--n] = '\0';
        if (n == 0) continue;                               // línea vacía
        if (_stricmp(line, "QUIT") == 0) break;             // salir

        // construir comando PUB
        _snprintf(out, sizeof(out), "PUB %s %s\n", TOPIC, line);

        if (send(sock, out, (int)strlen(out), 0) == SOCKET_ERROR) {
            printf("send fallo: %d\n", WSAGetLastError());
            break;
        }

        // leer respuesta del broker (p.ej., "OK pub\n")
        recvlen = recv(sock, recvbuf, sizeof(recvbuf)-1, 0);
        if (recvlen > 0) {
            recvbuf[recvlen] = '\0';
            printf("< %s", recvbuf);
        } else if (recvlen == 0) {
            printf("El broker cerro la conexion.\n");
            break;
        } else {
            printf("recv fallo: %d\n", WSAGetLastError());
            break;
        }
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}