// Reliable/unreliable UDP layer of the multiplayer network code (networking/networking.cpp), driven
// the way a game server is: the input is a sequence of UDP datagrams (2-byte little-endian length +
// payload; first payload byte is the NWT_* id) that a peer socket sends over loopback to the game's
// bound socket. nw_DoReceiveCallbacks reads them with recvfrom and dispatches to nw_WorkReliable /
// nw_HandleUnreliableData; nw_CheckListenSocket accepts connections and nw_ReceiveReliable /
// nw_Receive drain the delivered data, like the server loop does.
//
// State kept across inputs on purpose: the bound sockets and registered callbacks (set up once, as in
// the game). Every reliable socket is closed after each input so the connection table is reset.
#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include "appdatabase.h"
#include "networking.h"
#include "fuzz_assert.h"

int paged_in_count, paged_in_num;

// Game-executable globals networking.cpp references (Descent3/args.cpp, Descent3/init.cpp).
char GameArgs[30][100];
int FindArg(const char *, int) { return 0; }
class FuzzDatabase final : public oeAppDatabase {
public:
  bool create_record(const char *) override { return false; }
  bool lookup_record(const char *) override { return false; }
  bool read(const char *, char *entry, int *entrylen) override {
    if (entry && entrylen && *entrylen > 0) entry[0] = 0;
    return false;
  }
  bool read(const char *, void *, int) override { return false; }
  bool read(const char *, bool *) override { return false; }
  bool write(const char *, const char *, int) override { return false; }
  bool write(const char *, int) override { return false; }
  void get_user_name(char *buffer, size_t *size) override {
    if (buffer && size && *size) buffer[0] = 0;
  }
};
static FuzzDatabase g_db;
oeAppDatabase *Database = &g_db;

static int g_peer = -1;
static sockaddr_in g_target;

static void drain() {
  network_address from;
  static uint8_t buf[MAX_PACKET_SIZE * 4];
  nw_DoReceiveCallbacks();
  while (nw_CheckListenSocket(&from) != -1) {
  }
  for (uint32_t s = 0; s < MAXRELIABLESOCKETS; s++)
    while (nw_ReceiveReliable(s, buf, sizeof(buf)) > 0) {
    }
  while (nw_Receive(buf, &from) > 0) {
  }
  // throw away anything the game sent back to the peer (acks, I_AM_HERE, ...)
  while (recv(g_peer, buf, sizeof(buf), MSG_DONTWAIT) > 0) {
  }
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  static bool inited = false;
  if (!inited) {
    nw_InitNetworking();
    nw_InitSockets(0);
    network_address me;
    nw_GetMyAddress(&me);
    memset(&g_target, 0, sizeof(g_target));
    g_target.sin_family = AF_INET;
    g_target.sin_port = htons(me.port);
    g_target.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    g_peer = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in any{};
    any.sin_family = AF_INET;
    any.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(g_peer, (sockaddr *)&any, sizeof(any));
    inited = true;
  }
  size_t off = 0;
  int npkts = 0;
  while (off + 2 <= size && npkts++ < 64) {
    size_t len = data[off] | (data[off + 1] << 8);
    off += 2;
    if (len > size - off) len = size - off;
    if (len > 1400) len = 1400; // stays under the 1500-byte recvfrom buffer of nw_DoReceiveCallbacks
    if (len == 0) continue;
    if (sendto(g_peer, data + off, len, 0, (sockaddr *)&g_target, sizeof(g_target)) < 0) break;
    off += len;
    drain();
  }
  for (SOCKET s = 0; s < MAXRELIABLESOCKETS; s++)
    nw_CloseSocket(&s);
  drain();
  return 0;
}
