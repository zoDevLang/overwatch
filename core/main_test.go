package main

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

const admin = "test-admin-token"

func call(h http.Handler, method, path, token, body string) *httptest.ResponseRecorder {
	req := httptest.NewRequest(method, path, strings.NewReader(body))
	if token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}
	rec := httptest.NewRecorder()
	h.ServeHTTP(rec, req)
	return rec
}

func TestHealth(t *testing.T) {
	h := newHandler(NewRegistry(time.Now), admin)
	if rec := call(h, "GET", "/healthz", "", ""); rec.Code != 200 {
		t.Fatal(rec.Code)
	}
}

func TestEndToEnd(t *testing.T) {
	now := time.Now()
	reg := NewRegistry(func() time.Time { return now })
	h := newHandler(reg, admin)

	if rec := call(h, "GET", "/v1/devices", "wrong", ""); rec.Code != 401 {
		t.Fatal("admin auth not enforced", rec.Code)
	}
	var code struct{ Code string }
	_ = json.Unmarshal(call(h, "POST", "/v1/pairing-codes", admin, "").Body.Bytes(), &code)
	body := `{"code":"` + code.Code + `","name":"Lab PC"}`
	rec := call(h, "POST", "/agent/pair", "", body)
	if rec.Code != 201 {
		t.Fatal(rec.Code, rec.Body.String())
	}
	var paired struct {
		ID    string `json:"device_id"`
		Token string `json:"token"`
	}
	_ = json.Unmarshal(rec.Body.Bytes(), &paired)
	if rec := call(h, "POST", "/agent/pair", "", body); rec.Code != 401 {
		t.Fatal("pairing code reused", rec.Code)
	}

	beat := func(ram string) int {
		return call(h, "POST", "/agent/heartbeat", paired.Token, `{"inventory":{"ram":"`+ram+`"}}`).Code
	}
	status := func() string { return reg.Devices()[0].Status }

	if beat("16 GB") != 204 || status() != "online" {
		t.Fatal("baseline heartbeat", status())
	}
	beat("8 GB")
	beat("8 GB")
	d := reg.Devices()[0]
	if d.Status != "changed" || len(d.Changes) != 1 || d.Baseline["ram"] != "16 GB" {
		t.Fatalf("change detection: %+v", d)
	}
	if rec := call(h, "POST", "/v1/devices/"+paired.ID+"/changes/1/ack", admin, ""); rec.Code != 204 {
		t.Fatal("ack", rec.Code)
	}
	now = now.Add(offlineAfter + time.Second)
	if status() != "offline" {
		t.Fatal("expected offline", status())
	}
	beat("8 GB") // reconnect
	if status() != "online" {
		t.Fatal("expected online", status())
	}
	if rec := call(h, "DELETE", "/v1/devices/"+paired.ID, admin, ""); rec.Code != 204 {
		t.Fatal("revoke", rec.Code)
	}
	if beat("8 GB") != 401 {
		t.Fatal("revoked token still works")
	}
}

func TestExpiredPairingCode(t *testing.T) {
	now := time.Now()
	reg := NewRegistry(func() time.Time { return now })
	code := reg.NewPairingCode()
	now = now.Add(pairingTTL + time.Second)
	if _, _, err := reg.Pair(code, "x"); err != errBadCode {
		t.Fatal(err)
	}
}

func TestHeartbeatRejectsOversizedInventory(t *testing.T) {
	reg := NewRegistry(time.Now)
	code := reg.NewPairingCode()
	_, token, err := reg.Pair(code, "x")
	if err != nil {
		t.Fatal(err)
	}
	if err := reg.Heartbeat(token, map[string]string{"k": strings.Repeat("v", 300)}); err != errBadInput {
		t.Fatal("oversized value accepted:", err)
	}
}
