#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform/remote_scsi_transport.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void require(bool condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U)
        | ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24U);
    p[1] = (uint8_t)((v >> 16U) & 0xFFU);
    p[2] = (uint8_t)((v >> 8U) & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

static bool recv_exact(int fd, uint8_t *buf, size_t n)
{
    size_t got = 0U;
    while (got < n) {
        ssize_t r = recv(fd, buf + got, n - got, 0);
        if (r <= 0) {
            return false;
        }
        got += (size_t)r;
    }
    return true;
}

static bool send_exact(int fd, const uint8_t *buf, size_t n)
{
    size_t sent = 0U;
    while (sent < n) {
        ssize_t r = send(fd, buf + sent, n - sent, 0);
        if (r <= 0) {
            return false;
        }
        sent += (size_t)r;
    }
    return true;
}

typedef struct mock_server {
    int listen_fd;
    uint16_t port;
} mock_server;

static void *server_thread(void *arg)
{
    mock_server *srv = (mock_server *)arg;
    int client = accept(srv->listen_fd, NULL, NULL);
    if (client < 0) {
        return NULL;
    }

    for (;;) {
        uint8_t hdr[20];
        uint32_t req_id;
        uint32_t payload_len;
        uint8_t *payload = NULL;
        uint8_t reply_hdr[20];

        if (!recv_exact(client, hdr, sizeof(hdr))) {
            break;
        }
        req_id = read_be32(hdr + 8U);
        payload_len = read_be32(hdr + 16U);
        if (payload_len > 0U) {
            payload = (uint8_t *)malloc(payload_len);
            if (payload == NULL || !recv_exact(client, payload, payload_len)) {
                free(payload);
                break;
            }
        }

        memcpy(reply_hdr, "GDXT", 4U);
        reply_hdr[4] = 1U;
        reply_hdr[6] = 0U;
        reply_hdr[7] = 0U;
        write_be32(reply_hdr + 8U, req_id);
        write_be32(reply_hdr + 12U, 0U);

        if (hdr[5] == 3U) { /* PING -> PONG */
            reply_hdr[5] = 4U;
            write_be32(reply_hdr + 16U, 0U);
            (void)send_exact(client, reply_hdr, sizeof(reply_hdr));
        } else if (hdr[5] == 1U && payload != NULL && payload_len >= 32U) {
            uint8_t opcode = payload[16];
            uint8_t resp[32 + 4];
            memset(resp, 0, sizeof(resp));
            resp[0] = 2U; /* OP_SCSI */
            if (opcode == 0x12U) {
                /* INQUIRY: succeed with 4-byte payload */
                write_be32(resp + 12U, 4U);
                write_be32(resp + 28U, 4U);
                memcpy(resp + 32U, "GDOX", 4U);
                reply_hdr[5] = 2U;
                write_be32(reply_hdr + 16U, 36U);
                (void)send_exact(client, reply_hdr, sizeof(reply_hdr));
                (void)send_exact(client, resp, 36U);
            } else {
                /* Any other opcode: CHECK CONDITION with NOT READY / 3A / 00 */
                resp[1] = 0x02U;
                resp[2] = 1U;
                resp[3] = 0x02U;
                resp[4] = 0x3AU;
                resp[5] = 0x00U;
                reply_hdr[5] = 2U;
                write_be32(reply_hdr + 16U, 32U);
                (void)send_exact(client, reply_hdr, sizeof(reply_hdr));
                (void)send_exact(client, resp, 32U);
            }
        }
        free(payload);
    }

    close(client);
    return NULL;
}

int main(void)
{
    mock_server srv;
    struct sockaddr_in addr;
    socklen_t addr_len = sizeof(addr);
    pthread_t thread;
    char endpoint[64];
    gdox_scsi_transport transport;
    gdox_error error;
    uint8_t inquiry_cdb[6] = {0x12U, 0U, 0U, 0U, 4U, 0U};
    uint8_t tur_cdb[6] = {0x00U, 0U, 0U, 0U, 0U, 0U};
    uint8_t buf[4] = {0};
    size_t transferred = 0U;
    uint8_t sense[18] = {0};
    size_t sense_len = 0U;

    srv.listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    require(srv.listen_fd >= 0, "listen socket created");
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    require(
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) == 1,
        "loopback address parsed"
    );
    addr.sin_port = 0;
    require(bind(srv.listen_fd, (struct sockaddr *)&addr, sizeof(addr)) == 0, "bind succeeded");
    require(listen(srv.listen_fd, 1) == 0, "listen succeeded");
    require(getsockname(srv.listen_fd, (struct sockaddr *)&addr, &addr_len) == 0, "getsockname succeeded");
    srv.port = ntohs(addr.sin_port);

    require(pthread_create(&thread, NULL, server_thread, &srv) == 0, "server thread started");

    snprintf(endpoint, sizeof(endpoint), "tcp://127.0.0.1:%u", (unsigned int)srv.port);
    require(gdox_remote_scsi_transport_open(endpoint, &transport, &error), "remote transport opened");

    require(
        gdox_scsi_command_in(&transport, "INQUIRY", inquiry_cdb, sizeof(inquiry_cdb), buf, sizeof(buf), 5000U, &transferred, &error),
        "remote INQUIRY succeeded"
    );
    require(transferred == 4U && memcmp(buf, "GDOX", 4U) == 0, "INQUIRY data matched");

    require(
        !gdox_scsi_command_none(&transport, "TEST UNIT READY", tur_cdb, sizeof(tur_cdb), 5000U, &error),
        "TUR failed with check condition as expected"
    );
    require(
        gdox_scsi_transport_last_sense(&transport, sense, sizeof(sense), &sense_len),
        "captured sense returned"
    );
    require(sense_len == 18U && sense[0] == 0x70U && sense[2] == 0x02U && sense[12] == 0x3AU, "sense decoded cleanly");

    require(gdox_scsi_transport_reset(&transport, &error), "remote ping/reset succeeded");
    require(gdox_scsi_transport_close(&transport, &error), "remote transport closed");

    pthread_join(thread, NULL);
    close(srv.listen_fd);
    return 0;
}
