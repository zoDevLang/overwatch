//! OVERWATCH Agent. Phase 1 skeleton: identifies itself and exits.
//! It collects and sends nothing yet.

fn banner() -> String {
    format!(
        "OVERWATCH Agent {} ({}/{}) - monitoring not implemented yet",
        env!("CARGO_PKG_VERSION"),
        std::env::consts::OS,
        std::env::consts::ARCH
    )
}

fn main() {
    println!("{}", banner());
}

#[cfg(test)]
mod tests {
    #[test]
    fn banner_is_visible_and_honest() {
        let text = super::banner();
        assert!(text.starts_with("OVERWATCH Agent"));
        assert!(text.contains("not implemented"));
    }
}
