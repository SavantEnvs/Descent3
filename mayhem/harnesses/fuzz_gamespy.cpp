// GameSpy query responder of a hosting game server (Descent3/gamespy.cpp): unauthenticated UDP
// queries ("\basic\", "\info\", "\rules\", "\players\", "\status\", "\echo\...", "\secure\<key>")
// read by gspy_DoFrame with recvfrom, parsed by gspy_ParseReq (gspy_GetSecure / gspy_ContainsKey) and
// answered by the gspy_Do* responders and gspy_SendPacket (validate key, queryid).
//
// Driven as the game does it: the input is one datagram that a peer socket sends over loopback to the
// responder's bound socket, then gspy_DoFrame() (called every frame from GameLoop.cpp while a server
// runs) receives and answers it. The datagram is the input as is (up to the UDP maximum); recvfrom
// truncates it to MAX_GAMESPY_BUFFER, as on a real server.
//
// Set up once, as gspy_Init/gspy_StartGame do: a non-blocking UDP socket bound to 127.0.0.1 (an
// ephemeral port instead of 20142, so parallel jobs don't collide), the master-server list set to
// INADDR_NONE (no gamespy.cfg, so no heartbeats are sent), and the game marked running. The heartbeat
// timer is pushed out so a heartbeat never fires mid-run. Reset per input: the reply buffer, the
// validate key, the query id and the packet number; the replies sent to the peer are drained.
#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include "gamespy.h"
#include "networking.h"
#include "fuzz_assert.h"

#define MAX_GAMESPY_SERVERS 5 // Descent3/gamespy.cpp
#define MAX_GAMESPY_BUFFER 1400
extern SOCKET gspy_socket;
extern SOCKADDR_IN gspy_server[MAX_GAMESPY_SERVERS];
extern char gspy_outgoingbuffer[MAX_GAMESPY_BUFFER];
extern char gspy_validate[MAX_GAMESPY_BUFFER];
extern float gspy_last_heartbeat;
extern bool gspy_game_running;
extern int gspy_packetnumber;
extern int gspy_queryid;

static int g_peer = -1;
static sockaddr_in g_target;

static int bound_udp(sockaddr_in *addr) {
  int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s < 0) abort();
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(s, (sockaddr *)&a, sizeof(a)) != 0) abort();
  socklen_t len = sizeof(a);
  getsockname(s, (sockaddr *)&a, &len);
  int big = 1 << 20;
  setsockopt(s, SOL_SOCKET, SO_SNDBUF, &big, sizeof(big));
  setsockopt(s, SOL_SOCKET, SO_RCVBUF, &big, sizeof(big));
  make_nonblocking(s);
  if (addr) *addr = a;
  return s;
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  for (auto &a : gspy_server) {
    INADDR_SET_SUN_SADDR(&a.sin_addr, INADDR_NONE);
    a.sin_family = AF_INET;
  }
  gspy_socket = bound_udp(&g_target);
  g_peer = bound_udp(nullptr);
  gspy_StartGame(nullptr);
  gspy_last_heartbeat = 1e30f; // no heartbeat during the run (there are no master servers anyway)
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size > 65507) size = 65507; // largest UDP payload over IPv4
  gspy_outgoingbuffer[0] = 0;
  gspy_validate[0] = 0;
  gspy_queryid = 0;
  gspy_packetnumber = 0;
  sendto(g_peer, data, size, 0, (sockaddr *)&g_target, sizeof(g_target));
  gspy_DoFrame();
  static char reply[65536];
  while (recv(g_peer, reply, sizeof(reply), 0) > 0) {
  }
  return 0;
}
