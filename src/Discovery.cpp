#include "Discovery.h"

#include <WiFiUdp.h>

#include "Config.h"

namespace {
WiFiUDP udp;
char packetBuf[128];
}  // namespace

void Discovery::begin() { udp.begin(DISCOVERY_UDP_PORT); }

bool Discovery::poll(IPAddress &daemonIp, uint16_t &daemonPort) {
  int packetSize = udp.parsePacket();
  if (packetSize <= 0) return false;

  int len = udp.read(packetBuf, sizeof(packetBuf) - 1);
  if (len <= 0) return false;
  packetBuf[len] = '\0';

  // Beacon format: "CLAUDESTATUS:<wsPort>" - the daemon's IP comes from the
  // UDP packet's source address, so it doesn't need to be embedded too.
  String msg(packetBuf);
  if (!msg.startsWith(DISCOVERY_BEACON_PREFIX)) return false;

  String portStr = msg.substring(strlen(DISCOVERY_BEACON_PREFIX));
  long port = portStr.toInt();
  if (port <= 0 || port > 65535) return false;

  daemonIp = udp.remoteIP();
  daemonPort = static_cast<uint16_t>(port);
  return true;
}
