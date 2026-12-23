use serde::{Deserialize, Serialize};
use std::path::PathBuf;

#[derive(Serialize, Deserialize)]
pub struct Config {
    pub url: String,
    pub fingerprint: String,
    pub device_id: String,
    pub token: String,
}

pub fn path() -> PathBuf {
    if let Ok(p) = std::env::var("OVERWATCH_AGENT_CONFIG") {
        return PathBuf::from(p);
    }
    let home = std::env::var("HOME").or_else(|_| std::env::var("USERPROFILE")).unwrap_or_else(|_| ".".into());
    PathBuf::from(home).join(".overwatch-agent.json")
}

pub fn save(cfg: &Config) -> Result<(), String> {
    use std::io::Write;
    let text = serde_json::to_string_pretty(cfg).map_err(|e| e.to_string())?;
    let mut options = std::fs::OpenOptions::new();
    options.write(true).create(true).truncate(true);
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt;
        options.mode(0o600); // the token is a credential
    }
    let mut file = options.open(path()).map_err(|e| format!("cannot write {}: {e}", path().display()))?;
    file.write_all(text.as_bytes()).map_err(|e| e.to_string())
}

pub fn load() -> Result<Config, String> {
    let text = std::fs::read_to_string(path()).map_err(|_| format!("not paired yet (no {}). Run: overwatch-agent pair <server> <fingerprint> <code>", path().display()))?;
    serde_json::from_str(&text).map_err(|e| format!("bad config file: {e}"))
}
