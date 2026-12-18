#pragma once

#include <string_view>

namespace streamer {

inline constexpr int kProtocolVersion = 1;

inline constexpr unsigned short kIngestPort = 5001;
// The TLS auth server (see MULTI_USER_DESIGN.md's "Authentication"), its
// own port, separate from the plain-TCP ingest connection above, since
// only this one ever carries a password.
inline constexpr unsigned short kAuthPort = 5002;
// The web interface's HTTPS server, its own port too, even though it
// shares the auth server's cert (MULTI_USER_DESIGN.md: "no protocol
// multiplexing needed since they already have no reason to coexist on
// the same socket").
inline constexpr unsigned short kWebPort = 5003;
// The default Receiver address, used when neither a CLI --receiver flag
// nor a config file's "receiver_host" field supplies one (see
// Sender/src/net/receiver_endpoint.hpp for how either an IP or a
// hostname gets resolved). Change this to skip typing an address on
// every login if you always talk to the same server.
inline constexpr std::string_view kReceiverHost = "192.168.122.50";

// Default caps on concurrent connections per listener (see
// common/connection_limiter.hpp) -- a blunt, IP-agnostic backstop
// against unbounded thread/memory growth from a raw connection flood,
// not a per-source-IP rate limit (see README's "Restricting which
// interface the server listens on" for why one apparent address can be
// many real, distinct users behind a NAT/VPN gateway). Ingest
// connections are few but long-lived and heavy (a whole trajectory
// stream each); auth connections are many but brief (one login exchange
// each); web connections include a long-lived WS progress channel per
// open browser tab, so it gets the highest cap of the three. All three
// are CLI-overridable (--max-*-connections); these are just the
// defaults an operator gets by passing nothing.
inline constexpr std::size_t kDefaultMaxIngestConnections = 32;
inline constexpr std::size_t kDefaultMaxAuthConnections = 64;
inline constexpr std::size_t kDefaultMaxWebConnections = 256;

// Sender registration proof-of-work (see
// Receiver/src/auth/registration_pow.hpp for the server-side check and
// the full reasoning, Sender/src/auth/login_client.cpp for where the
// client solves it) -- shared here, not declared separately on each
// side, so client and server can't silently drift out of agreement
// about what a valid solution looks like. Hashcash-style, bound to a
// public timestamp rather than a server-issued challenge: the client
// and server are separate binaries with no shared source beyond
// common/, and AuthRequest is a single request/response exchange (see
// auth_protocol.proto's own comment) that a challenge round trip would
// have to break.
inline constexpr int kSenderRegistrationPowDifficulty = 4;
// How far a RegisterRequest's pow_timestamp may drift from the
// receiving server's own clock and still be accepted.
inline constexpr std::int64_t kSenderRegistrationPowFreshnessSeconds = 300;

}  // namespace streamer
