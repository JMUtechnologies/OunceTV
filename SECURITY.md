# Privacy and reporting

Keep the complete `config` folder private. It can contain account tokens, playlist URLs with embedded credentials, locally saved passwords and viewing history. An encoded password can be recovered by someone who has the file.

OunceTV writes `diagnostics.csv` locally. It contains timestamps, event names and numbers. The separate `kaivideo.log` can reveal titles, paths, server information or error details. Review what you share and omit addresses, credentials and identifiers. Never upload your settings or a full log to a public issue.

For ordinary bugs, file an [OunceTV issue](https://github.com/JMUtechnologies/OunceTV/issues) with a minimal example using fictional data. For a security issue, use GitHub's private vulnerability reporting option if available. If it is unavailable, request a private contact without posting sensitive details or reproduction steps publicly.

Keep certificate checking enabled and use trusted sources. The upstream updater is disabled in this preview. Get source updates from this repository.

The optional [offline Ethernet relay](docs/offline-ethernet.md) is for a dedicated cable. Keep the service private. It transports credentials over plain HTTP on that link. Add only origins you trust and stop the relay when it is idle.

The optional companion uses a trusted wired network. Enable remote controls only on a private link. The remote is off by default. On installations with an explicit local use_legacy_wired_account marker, the first empty account slot can read the existing wired account in the legacy prosperotv profile. The public package has no marker or account data.
