#include "libproto.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static uint8_t encode_byte0(uint8_t len) {
  return ((BEGASEP_VER & 0x07) << 5) | (len & 0x1f);
}

static void encode_header(uint8_t *buf, uint8_t type, uint8_t total_len,
                          uint16_t client_id) {
  buf[0] = encode_byte0(total_len);
  buf[1] = type;
  buf[2] = (client_id >> 8) & 0xff;
  buf[3] = client_id & 0xff;
}

proto_result proto_decode_header(const uint8_t *buf, begasep_header_t *hdr) {
  hdr->ver = (buf[0] >> 5) & 0x07;
  hdr->len = buf[0] & 0x1f;
  hdr->type = buf[1];
  hdr->client_id = ((uint16_t)buf[2] << 8) | buf[3];

  if (hdr->ver != BEGASEP_VER)
    return PROTO_ERR_VER;

  return PROTO_OK;
}

/*
 *SERVER->CLIENT
 */

void proto_build_accept(uint8_t *buf, uint16_t client_id) {
  encode_header(buf, MSG_ACCEPT, MSG_ACCEPT_LEN, client_id);
  uint32_t min_bet = htonl(BEGASEP_NUM_MIN);
  uint32_t max_bet = htonl(BEGASEP_NUM_MAX);

  memcpy(buf + HEADER_LEN, &min_bet, BET_FIELD_LEN);
  memcpy(buf + HEADER_LEN + BET_FIELD_LEN, &max_bet, BET_FIELD_LEN);
}

void proto_build_result(uint8_t *buf, uint16_t client_id, uint8_t status,
                        uint32_t winning_number) {
  encode_header(buf, MSG_RESULT, MSG_RESULT_LEN, client_id);
  buf[HEADER_LEN] = status;
  uint32_t w = htonl(winning_number);
  memcpy(buf + HEADER_LEN + 1, &w, BET_FIELD_LEN);
}

/*
 *CLIENT->SERVER
 */
proto_result proto_validate_open(const begasep_header_t *hdr) {
  if (hdr->type != MSG_OPEN)
    return PROTO_ERR_TYPE;

  if (hdr->len != MSG_OPEN_LEN)
    return PROTO_ERR_LEN;

  if (hdr->client_id != 0)
    return PROTO_ERR_ID;

  return PROTO_OK;
}
/*
 *BEGASEP_BET
 */
proto_result proto_validate_bet(const begasep_header_t *hdr, const uint8_t *buf,
                                uint16_t client_id, uint32_t *bet_num) {
  if (hdr->type != MSG_BET)
    return PROTO_ERR_TYPE;

  if (hdr->len != MSG_BET_LEN)
    return PROTO_ERR_LEN;

  if (hdr->client_id != client_id)
    return PROTO_ERR_ID;

  uint32_t bet;
  memcpy(&bet, buf + HEADER_LEN, BET_FIELD_LEN);
  bet = ntohl(bet);

  if (bet < BEGASEP_NUM_MIN || bet > BEGASEP_NUM_MAX)
    return PROTO_ERR_RANGE;

  *bet_num = bet;
  return PROTO_OK;
}

recv_result recv_fill(int fd, uint8_t *buf, int *got, int want) {
  int r = recv(fd, buf + *got, want - *got, 0);

  if (r == 0)
    return RECV_DISCONNECT;

  if (r < 0) {
    if (errno == EAGAIN || errno == EWOULDBLOCK)
      return RECV_AGAIN;
    return RECV_ERROR;
  }

  *got += r;
  return (*got == want) ? RECV_OK : RECV_AGAIN;
}
