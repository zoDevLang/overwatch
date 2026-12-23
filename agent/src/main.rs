//! OVERWATCH Agent. Runs in the foreground and prints what it does, so the
//! device owner can always see it. It has no hidden mode.

mod config;
mod inventory;
mod net;

use std::time::Duration;

const USAGE: &str = "OVERWATCH Agent {version} ({os}/{arch})

  overwatch-agent pair <https://server:port> <server-fingerprint> <pairing-code> [device name]
  overwatch-agent run
  overwatch-agent status

'pair' registers this device with the server. 'run' sends a heartbeat and a
small inventory (OS, CPU threads, RAM) every 30 seconds until you stop it.";

fn usage() -> String {
    USAGE
        .replace("{version}", env!("CARGO_PKG_VERSION"))
        .replace("{os}", std::env::consts::OS)
        .replace("{arch}", std::env::consts::ARCH)
}

async fn pair(args: &[String]) -> Result<(), String> {
    let [url, fp, code, rest @ ..] = args else {
        return Err(usage());
    };
    let endpoint = net::parse_url(url)?;
    let fingerprint = net::normalise_fingerprint(fp)?;
    let name = rest.first().cloned().unwrap_or_else(inventory::hostname);
    let body = serde_json::json!({ "code": code, "name": name }).to_string();
    let reply = net::post_json(&endpoint, &fingerprint, "/agent/pair", None, &body).await?;
    match reply.status {
        201 => {
            let v: serde_json::Value = serde_json::from_str(&reply.body).map_err(|_| "unexpected answer from server")?;
            let (Some(id), Some(token)) = (v["device_id"].as_str(), v["token"].as_str()) else {
                return Err("unexpected answer from server".into());
            };
            config::save(&config::Config { url: url.trim_end_matches('/').to_string(), fingerprint, device_id: id.into(), token: token.into() })?;
            println!("Paired as \"{name}\". Saved to {}. Now run: overwatch-agent run", config::path().display());
            Ok(())
        }
        401 => Err("the pairing code is wrong, expired or already used".into()),
        s => Err(format!("server refused pairing (HTTP {s})")),
    }
}

async fn run() -> Result<(), String> {
    let cfg = config::load()?;
    let endpoint = net::parse_url(&cfg.url)?;
    println!("Agent running for device {}. Press Ctrl+C to stop.", cfg.device_id);
    let mut failures = 0u32;
    loop {
        let body = serde_json::json!({ "inventory": inventory::collect() }).to_string();
        match net::post_json(&endpoint, &cfg.fingerprint, "/agent/heartbeat", Some(&cfg.token), &body).await {
            Ok(r) if r.status == 204 => {
                if failures > 0 {
                    println!("Reconnected to the server.");
                }
                failures = 0;
            }
            Ok(r) if r.status == 401 => {
                return Err("the server does not accept this device (it was removed, or the server lost its data). Pair again.".into());
            }
            Ok(r) => {
                failures += 1;
                eprintln!("Server answered HTTP {}, will retry.", r.status);
            }
            Err(e) => {
                failures += 1;
                eprintln!("Heartbeat failed: {e}. Will retry.");
            }
        }
        // Back off while the server is unreachable, up to one minute.
        let wait = if failures == 0 { 30 } else { (5 * failures as u64).min(60) };
        tokio::time::sleep(Duration::from_secs(wait)).await;
    }
}

fn status() -> Result<(), String> {
    let cfg = config::load()?;
    println!("Paired with {}\nDevice id: {}\nConfig: {}", cfg.url, cfg.device_id, config::path().display());
    Ok(())
}

#[tokio::main(flavor = "current_thread")]
async fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let result = match args.first().map(String::as_str) {
        Some("pair") => pair(&args[1..]).await,
        Some("run") => run().await,
        Some("status") => status(),
        _ => {
            println!("{}", usage());
            return;
        }
    };
    if let Err(e) = result {
        eprintln!("{e}");
        std::process::exit(1);
    }
}
