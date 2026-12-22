package main

import (
	"encoding/json"
	"net"
)

const discoveryProbe = "OVERWATCH_DISCOVER_V1"

// discoveryReply is public information only: no tokens or codes.
func discoveryReply(name string, port int, fp string) []byte {
	b, _ := json.Marshal(map[string]any{"v": 1, "name": name, "port": port, "fp": fp})
	return b
}

// trustedLAN limits replies to private, loopback and link-local senders.
func trustedLAN(ip net.IP) bool {
	return ip.IsLoopback() || ip.IsPrivate() || ip.IsLinkLocalUnicast()
}

// serveDiscovery answers LAN probes until the connection is closed.
func serveDiscovery(pc net.PacketConn, reply []byte) {
	buf := make([]byte, 64)
	for {
		n, addr, err := pc.ReadFrom(buf)
		if err != nil {
			return
		}
		ua, ok := addr.(*net.UDPAddr)
		if string(buf[:n]) != discoveryProbe || !ok || !trustedLAN(ua.IP) {
			continue
		}
		_, _ = pc.WriteTo(reply, addr)
	}
}
