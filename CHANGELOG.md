# Changelog

All notable changes to this project are documented in this file.

## Unreleased

- `vcvrack_add_cable` and `POST /cables` now accept an optional `color`
  (`red`, `yellow`, `green`, `blue`, `purple`), resolved against Rack's own cable
  palette, so generated patches can carry a readable signal-type convention.
  Omitting it keeps the previous behaviour.

## 2.1.0

- bumped plugin metadata for the `2.1.0` release
- added MCP prompts and improved tool guidance for patch-building flows
- added smarter module placement with `nearModuleId`
- improved module deletion safety
- added JSON helper unit tests and integration tests for the HTTP server
- improved build and packaging configuration across supported platforms

## 2.0.0

- initial VCV Rack 2 plugin release
- embedded local HTTP and MCP server inside the `MCP Server` Rack module
- added REST endpoints for patch inspection, module management, cable management, and patch save/load
- added CLI helper scripts and usage examples for automating Rack patches
