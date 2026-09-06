# Changelog

All notable changes to this project are documented in this file.

## Unreleased

- fixed `tools/call` responses echoing a nested argument `id` as the JSON-RPC id, which made `vcvrack_set_params`, `vcvrack_delete_module` and `vcvrack_delete_cable` appear to hang in MCP clients that serialise `"id"` after `"params"`
- added `parseJsonRpcId()` unit tests covering member order, nested argument ids, string and null ids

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
