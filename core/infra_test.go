package main

import (
	"encoding/json"
	"net"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestCertIsCreatedOnceAndStable(t *testing.T) {
	dir := t.TempDir()
	a, err := loadOrCreateCert(dir)
	if err != nil {
		t.Fatal(err)
	}
	b, err := loadOrCreateCert(dir)
	if err != nil || fingerprint(a) != fingerprint(b) {
		t.Fatal("certificate changed between starts", err)
	}
	if len(fingerprint(a)) != 64 {
		t.Fatal("bad fingerprint length")
	}
	if os.PathSeparator == '/' {
		st, _ := os.Stat(filepath.Join(dir, "key.pem"))
		if st.Mode().Perm() != 0o600 {
			t.Fatalf("key permissions %v", st.Mode().Perm())
		}
	}
	if got := prettyFingerprint("abcd12"); got != "AB:CD:12" {
		t.Fatal(got)
	}
}

func TestDiscovery(t *testing.T) {
	pc, err := net.ListenPacket("udp4", "127.0.0.1:0")
	if err != nil {
		t.Skip("udp unavailable:", err)
	}
	defer pc.Close()
	go serveDiscovery(pc, discoveryReply("host1", 8440, "ff00"))

	ask := func(msg string) []byte {
		c, _ := net.Dial("udp4", pc.LocalAddr().String())
		defer c.Close()
		_, _ = c.Write([]byte(msg))
		_ = c.SetReadDeadline(time.Now().Add(300 * time.Millisecond))
		buf := make([]byte, 512)
		n, err := c.Read(buf)
		if err != nil {
			return nil
		}
		return buf[:n]
	}
	if ask("garbage") != nil {
		t.Fatal("replied to an invalid probe")
	}
	var got struct {
		V    int
		Port int
		Fp   string
	}
	if err := json.Unmarshal(ask(discoveryProbe), &got); err != nil || got.V != 1 || got.Port != 8440 || got.Fp != "ff00" {
		t.Fatalf("bad reply %+v %v", got, err)
	}
	if trustedLAN(net.ParseIP("8.8.8.8")) || !trustedLAN(net.ParseIP("192.168.1.5")) {
		t.Fatal("trustedLAN wrong")
	}
}
