# protocol

The common language every game adapter speaks: the effect vocabulary, item and avatar formats, and message schemas.

- [ability.md](ability.md): the ability format, version 0.1 (one multi-word shout), with neutral units. [ability.schema.json](ability.schema.json) is the machine-checkable version.
- [bridge.md](bridge.md): bridge messages, version 0.1 (PROPOSED): how the game adapters and the local hub talk. [bridge.schema.json](bridge.schema.json) is the machine-checkable version.
- [avatar-link.md](avatar-link.md): avatar link, version 0.1: how any character appears and moves in any other game (method DECIDED, formats PROPOSED).
- [session.md](session.md): session messages, version 0.1 (PROPOSED): how launchers on different PCs form one play session (host and join by IP address, launcher L3a).
- [launcher-adapter.md](launcher-adapter.md): launcher adapter, version 0.1: what each game does for the launcher (characters, start straight into a world, ready). Exists DECIDED, contents PROPOSED.
- Still to come: item and world-manifest formats, and the Protobuf messages between running programs.
