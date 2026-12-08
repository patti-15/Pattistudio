# AI Integration

## Upstream state (verified in source)
- **Coproducer** dock: chat with an OpenAI-compatible provider (`coproducer/openaicompatibleprovider.cpp`)
  or a local llama-server (`SHOTCUT_ENABLE_LLAMA_SERVER`, default OFF).
- **MCP** server and client (`src/mcp/`) with a tool registry and project inspector.
- API key stored with `QSettings` (`settings.cpp`, `coproducer/apiKey`) → on Windows this is the
  registry in plain text. **Violates DES-082.d.**
- Speech-to-text via whisper.cpp jobs; model download dialog.

## Requirements to meet
- Provider connection via user API key, persistent until disconnected.
- Key in Windows Credential Manager (`CredWriteW/CredReadW`) — task AI-001. Never in project files,
  logs, screenshots, diagnostics, handoffs.
- AI help scope: editing techniques, app usage, effects, troubleshooting, tools.
- No unrestricted filesystem access; media sent to a provider only after explicit per-action consent.
- AI timeline edits (conditional): only allow-listed, undoable MCP tools; review upstream tool list first.
- Do not assume ChatGPT Plus / Claude Pro include API credits — API usage is billed separately.
- Subtitles: whisper.cpp model must download automatically (no manual model management).
