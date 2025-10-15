#include <stdio.h>
#include <string.h>
#include <winsock2.h>

#define SERVER_IP   "127.0.0.1"
#define SERVER_PORT 8080
#define BUFFER_SIZE 1024

int main() {
    WSADATA wsa;
    SOCKET sock = INVALID_SOCKET;
    struct sockaddr_in server;
    char sendbuf[BUFFER_SIZE] = "SUB A_vs_B\n";  // un solo \n es suficiente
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

    // 1️⃣ Suscribirse
    if (send(sock, sendbuf, (int)strlen(sendbuf), 0) == SOCKET_ERROR) {
        printf("send fallo: %d\n", WSAGetLastError());
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    printf("Suscrito al tema A_vs_B. Esperando mensajes...\n");

    // 2️⃣ Escuchar continuamente
    while (1) {
        recvlen = recv(sock, recvbuf, BUFFER_SIZE - 1, 0);
        if (recvlen > 0) {
            recvbuf[recvlen] = '\0';
            printf("%s", recvbuf);
        } else if (recvlen == 0) {
            printf("Servidor cerro la conexion\n");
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