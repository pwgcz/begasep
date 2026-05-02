#ifndef LIBPROTO_H
#define LIBPROTO_H
#include <stdint.h>

#define HEADER_LEN 4
#define BET_FIELD_LEN 4

#define BEGASEP_NUM_MIN 0xe0ffff00u
#define BEGASEP_NUM_MAX 0xe0ffffaau
#define BEGASEP_VER 1

#define MSG_OPEN 1
#define MSG_ACCEPT 2
#define MSG_BET 3
#define MSG_RESULT 4

#define MSG_OPEN_LEN 4
#define MSG_ACCEPT_LEN 12
#define MSG_BET_LEN 8
#define MSG_RESULT_LEN 9

typedef struct {
  uint8_t ver;
  uint8_t len;
  uint8_t type;
  uint16_t client_id;
} begasep_header_t;

typedef enum {
  PROTO_OK = 0,
  PROTO_ERR_VER,
  PROTO_ERR_LEN,
  PROTO_ERR_TYPE,
  PROTO_ERR_ID,
  PROTO_ERR_RANGE,
} proto_result;

typedef enum {
  RECV_OK = 0,
  RECV_DISCONNECT,
  RECV_AGAIN,
  RECV_ERROR,
} recv_result;

proto_result proto_decode_header(const uint8_t *buf, begasep_header_t *hdr);

void proto_build_accept(uint8_t *buf, uint16_t client_id);
void proto_build_result(uint8_t *buf, uint16_t client_id, uint8_t status,
                        uint32_t winning_number);
proto_result proto_validate_open(const begasep_header_t *hdr);
proto_result proto_validate_bet(const begasep_header_t *hdr, const uint8_t *buf,
                                uint16_t client_id, uint32_t *bet_num);

/* Single recv call; accumulates into buf[*got..want]. Returns RECV_OK when
   complete, RECV_AGAIN when partial (caller must retry on next epoll event). */
recv_result recv_fill(int fd, uint8_t *buf, int *got, int want);
#endif
