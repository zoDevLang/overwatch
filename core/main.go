// Command overwatch-core is the central server.
package main

import (
	"crypto/subtle"
	"crypto/tls"
	"encoding/json"
	"errors"
	"log"
	"net"
	"net/http"
	"os"
	"strconv"
	"strings"
	"time"
)

func bearer(r *http.Request) string {
	t, _ := strings.CutPrefix(r.Header.Get("Authorization"), "Bearer ")
	return t
}

func reply(w http.ResponseWriter, code int, v any) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(code)
	_ = json.NewEncoder(w).Encode(v)
}

func fail(w http.ResponseWriter, err error) {
	code := http.StatusBadRequest
	switch {
	case errors.Is(err, errBadCode), errors.Is(err, errBadToken):
		code = http.StatusUnauthorized
	case errors.Is(err, errNotFound):
		code = http.StatusNotFound
	}
	reply(w, code, map[string]string{"error": err.Error()})
}

func decode(w http.ResponseWriter, r *http.Request, v any) bool {
	dec := json.NewDecoder(http.MaxBytesReader(w, r.Body, 1<<20))
	if err := dec.Decode(v); err != nil {
		fail(w, errBadInput)
		return false
	}
	return true
}

func newHandler(reg *Registry, adminToken string) http.Handler {
	mux := http.NewServeMux()
	admin := func(pattern string, h http.HandlerFunc) {
		mux.HandleFunc(pattern, func(w http.ResponseWriter, r *http.Request) {
			if adminToken == "" || subtle.ConstantTimeCompare([]byte(bearer(r)), []byte(adminToken)) != 1 {
				reply(w, http.StatusUnauthorized, map[string]string{"error": "unauthorized"})
				return
			}
			h(w, r)
		})
	}

	mux.HandleFunc("GET /healthz", func(w http.ResponseWriter, _ *http.Request) {
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"status":"ok"}`))
	})
	admin("POST /v1/pairing-codes", func(w http.ResponseWriter, _ *http.Request) {
		reply(w, http.StatusCreated, map[string]string{"code": reg.NewPairingCode()})
	})
	admin("GET /v1/devices", func(w http.ResponseWriter, _ *http.Request) {
		reply(w, http.StatusOK, reg.Devices())
	})
	admin("POST /v1/devices/{id}/changes/{change}/ack", func(w http.ResponseWriter, r *http.Request) {
		n, err := strconv.Atoi(r.PathValue("change"))
		if err != nil {
			fail(w, errBadInput)
			return
		}
		if err := reg.Acknowledge(r.PathValue("id"), n); err != nil {
			fail(w, err)
			return
		}
		w.WriteHeader(http.StatusNoContent)
	})
	admin("DELETE /v1/devices/{id}", func(w http.ResponseWriter, r *http.Request) {
		if err := reg.Revoke(r.PathValue("id")); err != nil {
			fail(w, err)
			return
		}
		w.WriteHeader(http.StatusNoContent)
	})

	// Agent endpoints. A temporary HTTP form of the planned gRPC protocol.
	mux.HandleFunc("POST /agent/pair", func(w http.ResponseWriter, r *http.Request) {
		var in struct{ Code, Name string }
		if !decode(w, r, &in) {
			return
		}
		id, token, err := reg.Pair(in.Code, in.Name)
		if err != nil {
			fail(w, err)
			return
		}
		reply(w, http.StatusCreated, map[string]string{"device_id": id, "token": token})
	})
	mux.HandleFunc("POST /agent/heartbeat", func(w http.ResponseWriter, r *http.Request) {
		var in struct{ Inventory map[string]string }
		if !decode(w, r, &in) {
			return
		}
		if err := reg.Heartbeat(bearer(r), in.Inventory); err != nil {
			fail(w, err)
			return
		}
		w.WriteHeader(http.StatusNoContent)
	})
	return mux
}

func env(key, fallback string) string {
	if v := os.Getenv(key); v != "" {
		return v
	}
	return fallback
}

func main() {
	adminToken := os.Getenv("OVERWATCH_ADMIN_TOKEN")
	if len(adminToken) < 32 {
		log.Fatal("set OVERWATCH_ADMIN_TOKEN to a random value of at least 32 characters")
	}
	addr := env("OVERWATCH_ADDR", "0.0.0.0:8440")
	_, portText, err := net.SplitHostPort(addr)
	port, perr := strconv.Atoi(portText)
	if err != nil || perr != nil {
		log.Fatalf("bad OVERWATCH_ADDR %q", addr)
	}
	cert, err := loadOrCreateCert(env("OVERWATCH_DATA", "data"))
	if err != nil {
		log.Fatalf("certificate: %v", err)
	}
	fp := fingerprint(cert)
	log.Printf("TLS fingerprint (SHA-256): %s", prettyFingerprint(fp))
	log.Printf("Enter this fingerprint in the dashboard to trust this server.")

	host, _ := os.Hostname()
	if pc, err := net.ListenPacket("udp4", env("OVERWATCH_DISCOVERY_ADDR", ":8441")); err == nil {
		go serveDiscovery(pc, discoveryReply(host, port, fp))
	} else {
		log.Printf("LAN discovery disabled: %v", err)
	}

	srv := &http.Server{
		Addr:              addr,
		Handler:           newHandler(NewRegistry(time.Now), adminToken),
		TLSConfig:         &tls.Config{Certificates: []tls.Certificate{cert}, MinVersion: tls.VersionTLS12},
		ReadHeaderTimeout: 5 * time.Second,
		ReadTimeout:       15 * time.Second,
		WriteTimeout:      15 * time.Second,
	}
	log.Printf("overwatch-core listening on https://%s", addr)
	log.Fatal(srv.ListenAndServeTLS("", ""))
}
