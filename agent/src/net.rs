//! Minimal HTTPS client that only trusts one pinned server certificate.

use std::sync::Arc;
use std::time::Duration;

use rustls::client::danger::{HandshakeSignatureValid, ServerCertVerified, ServerCertVerifier};
use rustls::crypto::{ring, CryptoProvider};
use rustls::pki_types::{CertificateDer, ServerName, UnixTime};
use rustls::{ClientConfig, DigitallySignedStruct, SignatureScheme};
use sha2::{Digest, Sha256};
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::TcpStream;
use tokio::time::timeout;
use tokio_rustls::TlsConnector;

const LIMIT: usize = 1 << 20;
const STEP: Duration = Duration::from_secs(10);

pub fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

/// Accepts fingerprints as printed by the server (colons, any case).
pub fn normalise_fingerprint(text: &str) -> Result<String, String> {
    let fp: String = text.chars().filter(|c| *c != ':' && !c.is_whitespace()).collect::<String>().to_lowercase();
    if fp.len() == 64 && fp.chars().all(|c| c.is_ascii_hexdigit()) {
        Ok(fp)
    } else {
        Err("the fingerprint must be 64 hex characters, as printed by the server".into())
    }
}

#[derive(Debug, PartialEq)]
pub struct Endpoint {
    pub host: String,
    pub port: u16,
}

pub fn parse_url(url: &str) -> Result<Endpoint, String> {
    let rest = url.trim().strip_prefix("https://").ok_or("the server address must start with https://")?;
    let rest = rest.trim_end_matches('/');
    let (host, port) = match rest.rsplit_once(':') {
        Some((h, p)) if !h.ends_with(']') || h.starts_with('[') => (h, p.parse::<u16>().map_err(|_| "bad port in server address")?),
        _ => (rest, 443),
    };
    let host = host.trim_start_matches('[').trim_end_matches(']');
    if host.is_empty() || host.contains('/') {
        return Err("bad server address".into());
    }
    Ok(Endpoint { host: host.to_string(), port })
}

#[derive(Debug)]
struct Pinned {
    fingerprint: String,
    provider: Arc<CryptoProvider>,
}

impl ServerCertVerifier for Pinned {
    fn verify_server_cert(
        &self,
        end_entity: &CertificateDer<'_>,
        _intermediates: &[CertificateDer<'_>],
        _name: &ServerName<'_>,
        _ocsp: &[u8],
        _now: UnixTime,
    ) -> Result<ServerCertVerified, rustls::Error> {
        if hex(&Sha256::digest(end_entity.as_ref())) == self.fingerprint {
            Ok(ServerCertVerified::assertion())
        } else {
            Err(rustls::Error::General("server certificate does not match the pinned fingerprint".into()))
        }
    }

    fn verify_tls12_signature(&self, message: &[u8], cert: &CertificateDer<'_>, dss: &DigitallySignedStruct) -> Result<HandshakeSignatureValid, rustls::Error> {
        rustls::crypto::verify_tls12_signature(message, cert, dss, &self.provider.signature_verification_algorithms)
    }

    fn verify_tls13_signature(&self, message: &[u8], cert: &CertificateDer<'_>, dss: &DigitallySignedStruct) -> Result<HandshakeSignatureValid, rustls::Error> {
        rustls::crypto::verify_tls13_signature(message, cert, dss, &self.provider.signature_verification_algorithms)
    }

    fn supported_verify_schemes(&self) -> Vec<SignatureScheme> {
        self.provider.signature_verification_algorithms.supported_schemes()
    }
}

pub struct Response {
    pub status: u16,
    pub body: String,
}

/// Sends one JSON POST over a fresh connection. The server's certificate must match `fingerprint`.
pub async fn post_json(ep: &Endpoint, fingerprint: &str, path: &str, bearer: Option<&str>, body: &str) -> Result<Response, String> {
    let provider = Arc::new(ring::default_provider());
    let config = ClientConfig::builder_with_provider(provider.clone())
        .with_safe_default_protocol_versions()
        .map_err(|e| e.to_string())?
        .dangerous()
        .with_custom_certificate_verifier(Arc::new(Pinned { fingerprint: fingerprint.to_string(), provider }))
        .with_no_client_auth();
    let name = match ep.host.parse::<std::net::IpAddr>() {
        Ok(ip) => ServerName::IpAddress(ip.into()),
        Err(_) => ServerName::try_from(ep.host.clone()).map_err(|_| "bad server name".to_string())?,
    };

    let tcp = timeout(STEP, TcpStream::connect((ep.host.as_str(), ep.port)))
        .await
        .map_err(|_| "connection timed out".to_string())?
        .map_err(|e| format!("cannot reach the server: {e}"))?;
    let mut tls = timeout(STEP, TlsConnector::from(Arc::new(config)).connect(name, tcp))
        .await
        .map_err(|_| "TLS handshake timed out".to_string())?
        .map_err(|e| format!("TLS failed: {e}"))?;

    let auth = bearer.map(|t| format!("Authorization: Bearer {t}\r\n")).unwrap_or_default();
    let request = format!(
        "POST {path} HTTP/1.1\r\nHost: {}:{}\r\nContent-Type: application/json\r\nContent-Length: {}\r\n{auth}Connection: close\r\n\r\n{body}",
        ep.host,
        ep.port,
        body.len()
    );
    timeout(STEP, tls.write_all(request.as_bytes())).await.map_err(|_| "send timed out".to_string())?.map_err(|e| e.to_string())?;

    let mut raw = Vec::new();
    let read = async {
        let mut chunk = [0u8; 4096];
        loop {
            match tls.read(&mut chunk).await {
                Ok(0) => break Ok(()),
                Ok(n) => {
                    raw.extend_from_slice(&chunk[..n]);
                    if raw.len() > LIMIT {
                        break Err("response too large".to_string());
                    }
                }
                // Some servers close without a TLS close_notify; the data so far is complete enough.
                Err(e) if e.kind() == std::io::ErrorKind::UnexpectedEof => break Ok(()),
                Err(e) => break Err(e.to_string()),
            }
        }
    };
    timeout(STEP, read).await.map_err(|_| "response timed out".to_string())??;
    parse_response(&raw)
}

pub fn parse_response(raw: &[u8]) -> Result<Response, String> {
    let split = raw.windows(4).position(|w| w == b"\r\n\r\n").ok_or("malformed response")?;
    let head = String::from_utf8_lossy(&raw[..split]).to_string();
    let body = &raw[split + 4..];
    let status: u16 = head
        .lines()
        .next()
        .and_then(|l| l.split_whitespace().nth(1))
        .and_then(|s| s.parse().ok())
        .ok_or("malformed status line")?;
    let chunked = head.lines().any(|l| l.to_ascii_lowercase().starts_with("transfer-encoding:") && l.to_ascii_lowercase().contains("chunked"));
    let body = if chunked { decode_chunked(body)? } else { body.to_vec() };
    Ok(Response { status, body: String::from_utf8_lossy(&body).to_string() })
}

fn decode_chunked(mut data: &[u8]) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    loop {
        let eol = data.windows(2).position(|w| w == b"\r\n").ok_or("bad chunked body")?;
        let size = usize::from_str_radix(String::from_utf8_lossy(&data[..eol]).split(';').next().unwrap_or("").trim(), 16).map_err(|_| "bad chunk size")?;
        data = &data[eol + 2..];
        if size == 0 {
            return Ok(out);
        }
        if data.len() < size + 2 {
            return Err("truncated chunk".into());
        }
        out.extend_from_slice(&data[..size]);
        data = &data[size + 2..];
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn fingerprint_formats() {
        let fp = "50:5F:38:44:0F:4A:5A:34:FE:A4:A2:72:99:96:B6:FB:45:0E:C4:28:29:5A:3D:D2:28:98:06:75:9B:AA:5D:8D";
        assert_eq!(normalise_fingerprint(fp).unwrap().len(), 64);
        assert!(normalise_fingerprint("abc").is_err());
        assert!(normalise_fingerprint(&"zz".repeat(32)).is_err());
    }

    #[test]
    fn urls() {
        assert_eq!(parse_url("https://127.0.0.1:8440").unwrap(), Endpoint { host: "127.0.0.1".into(), port: 8440 });
        assert_eq!(parse_url("https://example.com/").unwrap().port, 443);
        assert!(parse_url("http://example.com:80").is_err());
        assert!(parse_url("https://:80").is_err());
    }

    #[test]
    fn responses() {
        let r = parse_response(b"HTTP/1.1 201 Created\r\nContent-Length: 2\r\n\r\n{}").unwrap();
        assert_eq!((r.status, r.body.as_str()), (201, "{}"));
        let r = parse_response(b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n2\r\nde\r\n0\r\n\r\n").unwrap();
        assert_eq!(r.body, "abcde");
        assert!(parse_response(b"garbage").is_err());
    }
}
