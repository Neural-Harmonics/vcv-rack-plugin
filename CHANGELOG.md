# Changelog

All notable changes to this project are documented in this file.

## Unreleased

- fixed `vcvrack_set_params` hanging until the client timed out: the JSON-RPC response
  carried a nested param `"id"` instead of the request id, so clients could never match
  the reply to their request. The parameters were applied, only the response was lost.
- added unit tests covering `parseJsonRpcId`, including nested-id envelopes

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
