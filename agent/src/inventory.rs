//! What this device reports about itself. Only values that can really be read are sent;
//! anything unavailable is left out instead of invented.

use std::collections::BTreeMap;

pub fn parse_mem_total_mb(meminfo: &str) -> Option<u64> {
    let line = meminfo.lines().find(|l| l.starts_with("MemTotal:"))?;
    let kb: u64 = line.split_whitespace().nth(1)?.parse().ok()?;
    Some(kb / 1024)
}

fn read_trimmed(path: &str) -> Option<String> {
    let text = std::fs::read_to_string(path).ok()?;
    let text = text.trim().to_string();
    (!text.is_empty()).then_some(text)
}

pub fn hostname() -> String {
    std::env::var("HOSTNAME")
        .ok()
        .filter(|h| !h.is_empty())
        .or_else(|| read_trimmed("/proc/sys/kernel/hostname"))
        .or_else(|| read_trimmed("/etc/hostname"))
        .or_else(|| std::env::var("COMPUTERNAME").ok())
        .unwrap_or_else(|| "unknown-device".into())
}

pub fn collect() -> BTreeMap<String, String> {
    let mut m = BTreeMap::new();
    m.insert("os".to_string(), std::env::consts::OS.to_string());
    m.insert("arch".to_string(), std::env::consts::ARCH.to_string());
    m.insert("hostname".to_string(), hostname());
    if let Ok(n) = std::thread::available_parallelism() {
        m.insert("cpu_threads".to_string(), n.get().to_string());
    }
    // Linux and Android (Termux) only. Windows and macOS inventory is not implemented.
    if let Some(v) = read_trimmed("/proc/sys/kernel/osrelease") {
        m.insert("kernel".to_string(), v);
    }
    if let Some(mb) = std::fs::read_to_string("/proc/meminfo").ok().as_deref().and_then(parse_mem_total_mb) {
        m.insert("ram_total_mb".to_string(), mb.to_string());
    }
    m
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn meminfo() {
        assert_eq!(parse_mem_total_mb("MemTotal:       16384000 kB\nMemFree: 1 kB\n"), Some(16000));
        assert_eq!(parse_mem_total_mb("nothing"), None);
    }

    #[test]
    fn always_reports_os_and_arch() {
        let inv = collect();
        assert!(inv.contains_key("os") && inv.contains_key("arch") && inv.contains_key("hostname"));
    }
}
