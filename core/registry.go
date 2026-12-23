package main

import (
	"crypto/rand"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"sort"
	"strings"
	"sync"
	"time"
)

// Registry holds devices in memory. Persistence (SQLite/PostgreSQL) is not implemented.

const (
	pairingTTL   = 10 * time.Minute
	offlineAfter = 90 * time.Second
)

var (
	errBadCode  = errors.New("invalid or expired pairing code")
	errBadToken = errors.New("unknown device token")
	errNotFound = errors.New("not found")
	errBadInput = errors.New("invalid input")
)

type Change struct {
	ID           int       `json:"id"`
	Property     string    `json:"property"`
	Previous     string    `json:"previous"`
	Current      string    `json:"current"`
	DetectedAt   time.Time `json:"detected_at"`
	Acknowledged bool      `json:"acknowledged"`
}

type Device struct {
	ID         string            `json:"id"`
	Name       string            `json:"name"`
	Registered time.Time         `json:"registered_at"`
	LastSeen   time.Time         `json:"last_seen_at"`
	Online     bool              `json:"online"`
	Status     string            `json:"status"`
	Baseline   map[string]string `json:"baseline"`
	Current    map[string]string `json:"current"`
	Changes    []Change          `json:"changes"`
}

type Registry struct {
	mu      sync.Mutex
	now     func() time.Time
	codes   map[string]time.Time // hash -> expiry
	tokens  map[string]string    // hash -> device id
	devices map[string]*Device
	nextID  int
}

func NewRegistry(now func() time.Time) *Registry {
	return &Registry{now: now, codes: map[string]time.Time{}, tokens: map[string]string{}, devices: map[string]*Device{}}
}

func secret(n int) string {
	b := make([]byte, n)
	if _, err := rand.Read(b); err != nil {
		panic(err) // no safe fallback without randomness
	}
	return hex.EncodeToString(b)
}

func hash(s string) string {
	sum := sha256.Sum256([]byte(s))
	return hex.EncodeToString(sum[:])
}

// NewPairingCode returns a single-use code.
func (r *Registry) NewPairingCode() string {
	r.mu.Lock()
	defer r.mu.Unlock()
	for h, expiry := range r.codes {
		if r.now().After(expiry) {
			delete(r.codes, h)
		}
	}
	code := secret(8)
	r.codes[hash(code)] = r.now().Add(pairingTTL)
	return code
}

// Pair consumes a code and returns the new device id and its secret token.
func (r *Registry) Pair(code, name string) (string, string, error) {
	name = strings.TrimSpace(name)
	if name == "" || len(name) > 100 {
		return "", "", errBadInput
	}
	r.mu.Lock()
	defer r.mu.Unlock()
	expiry, ok := r.codes[hash(code)]
	if !ok || r.now().After(expiry) {
		return "", "", errBadCode
	}
	delete(r.codes, hash(code))
	id, token := secret(16), secret(32)
	r.devices[id] = &Device{ID: id, Name: name, Registered: r.now(), Changes: []Change{}}
	r.tokens[hash(token)] = id
	return id, token, nil
}

// Heartbeat identifies the device by its token only. The first inventory
// becomes the baseline; later differences create changes.
func (r *Registry) Heartbeat(token string, inventory map[string]string) error {
	r.mu.Lock()
	defer r.mu.Unlock()
	d, ok := r.devices[r.tokens[hash(token)]]
	if !ok {
		return errBadToken
	}
	if len(inventory) > 64 {
		return errBadInput
	}
	for k, v := range inventory {
		if len(k) > 64 || len(v) > 256 {
			return errBadInput
		}
	}
	d.LastSeen = r.now()
	if len(inventory) == 0 {
		return nil
	}
	if d.Baseline == nil {
		d.Baseline = clone(inventory)
		d.Current = clone(inventory)
		return nil
	}
	keys := map[string]bool{}
	for k := range d.Current {
		keys[k] = true
	}
	for k := range inventory {
		keys[k] = true
	}
	sorted := make([]string, 0, len(keys))
	for k := range keys {
		sorted = append(sorted, k)
	}
	sort.Strings(sorted)
	// Compare with the last report, so one change is recorded once.
	for _, k := range sorted {
		if d.Current[k] != inventory[k] {
			r.nextID++
			d.Changes = append(d.Changes, Change{ID: r.nextID, Property: k,
				Previous: d.Current[k], Current: inventory[k], DetectedAt: r.now()})
		}
	}
	d.Current = clone(inventory)
	return nil
}

// Acknowledge marks a change reviewed. It does not touch the baseline.
func (r *Registry) Acknowledge(deviceID string, changeID int) error {
	r.mu.Lock()
	defer r.mu.Unlock()
	if d, ok := r.devices[deviceID]; ok {
		for i := range d.Changes {
			if d.Changes[i].ID == changeID {
				d.Changes[i].Acknowledged = true
				return nil
			}
		}
	}
	return errNotFound
}

// Revoke removes a device and invalidates its token.
func (r *Registry) Revoke(deviceID string) error {
	r.mu.Lock()
	defer r.mu.Unlock()
	if _, ok := r.devices[deviceID]; !ok {
		return errNotFound
	}
	delete(r.devices, deviceID)
	for h, id := range r.tokens {
		if id == deviceID {
			delete(r.tokens, h)
		}
	}
	return nil
}

// Devices returns copies with connection and status computed.
func (r *Registry) Devices() []Device {
	r.mu.Lock()
	defer r.mu.Unlock()
	out := make([]Device, 0, len(r.devices))
	for _, d := range r.devices {
		c := *d
		c.Baseline, c.Current = clone(d.Baseline), clone(d.Current)
		c.Changes = append([]Change{}, d.Changes...)
		c.Online = !c.LastSeen.IsZero() && r.now().Sub(c.LastSeen) <= offlineAfter
		c.Status = "offline"
		if c.Online {
			c.Status = "online"
		}
		for _, ch := range c.Changes {
			if !ch.Acknowledged {
				c.Status = "changed"
			}
		}
		out = append(out, c)
	}
	sort.Slice(out, func(i, j int) bool { return out[i].Name < out[j].Name })
	return out
}

func clone(m map[string]string) map[string]string {
	if m == nil {
		return nil
	}
	out := make(map[string]string, len(m))
	for k, v := range m {
		out[k] = v
	}
	return out
}
