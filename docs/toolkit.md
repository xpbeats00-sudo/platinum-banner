# DESTINY 1 PC PORT — DEVELOPMENT TOOLKIT INSTALLATION

You are responsible for preparing this repository for a serious Destiny 1 native Windows PC port and reverse-engineering project.

Your assignment is to install, configure, verify and document the development skills, plugins, MCP integrations and supporting tools required for the project.

## 1. Project context

Target game:
- Destiny 1
- PlayStation 4
- Update 2.6.0.2
- Final game update
- Approximately 49 GB of package data
- Manifest containing approximately 2,105 files

Target platform:
- Windows 11 x64
- Native C++20/23 application
- DirectX 12 or Vulkan
- No console emulator as the final runtime

## 2. Install and evaluate Claude Code plugins

Evaluate and install the following:

1. Ghidra Claude Plugin
   Repository: https://github.com/sadnescity/claude-plugins

2. REA — Reverse Engineer Anything
   Repository: https://github.com/morluto/rea

3. Superpowers
   Repository: https://github.com/obra/superpowers

4. ReVa Reverse Engineering Assistant
   Repository: https://github.com/cyberkaida/reverse-engineering-assistant

Requirements:
- Read each repository's current installation instructions.
- Check compatibility with the installed Claude Code version.
- Install the plugins that are compatible and useful.
- Avoid duplicate Ghidra MCP integrations.
- Configure MCP servers using project-level configuration where appropriate.
- Never expose API keys, tokens or credentials.
- Do not install abandoned or suspicious dependencies.

If a plugin requires additional software, document the missing prerequisite instead of pretending it is installed.

## 3. Create project-specific Agent Skills

Create the following directories and SKILL.md files under .claude/skills/:

- destiny-reverse-engineering
- ps4-package-analysis
- tiger-engine-research
- asset-pipeline
- ghidra-workflows
- cpp-native-engine
- graphics-rendering
- gameplay-reconstruction
- binary-validation
- technical-documentation

Each skill must contain:
- YAML frontmatter with a useful name and description.
- Detailed task instructions.
- Required tools and prerequisites.
- Recommended workflows.
- Validation procedures.
- Expected outputs.
- Failure handling.

Do not create empty or superficial skills.

## 4. Create specialist subagents

Create project-level subagents for:

1. Reverse Engineer
2. Asset Engineer
3. Graphics Engineer
4. QA Engineer

Give each a defined responsibility, tools, limitations and reporting format.

## 5. Establish the development environment

Audit the existing Windows environment and check:

- Visual Studio 2022 and C++ workload
- MSVC compiler
- Windows SDK
- CMake
- Ninja
- Git
- Python 3
- Ghidra
- Java/JDK
- Blender
- RenderDoc
- 7-Zip

Do not reinstall software that is already correctly configured.

Separate mandatory dependencies from optional tools.

## 6. Create project documentation

Create:

- CLAUDE.md
- docs/TOOLCHAIN.md
- docs/PLUGIN_INVENTORY.md
- docs/SKILLS_INVENTORY.md
- docs/MCP_CONFIGURATION.md
- docs/REVERSE_ENGINEERING_WORKFLOW.md
- docs/ASSET_PIPELINE.md
- docs/DEVELOPMENT_STANDARDS.md

Document installed versions, configuration locations, prerequisites and verification results.

## 7. Security and research rules

- Never modify original game archives.
- Never overwrite original game files.
- Preserve original package hashes.
- Work on copies when analysis requires modification.
- Do not claim an executable or package has been analyzed unless it actually has.
- Do not fabricate reverse-engineering findings.
- Respect software licensing and access restrictions.
- Do not attempt to bypass DRM, account security or access controls.
- Record uncertainty and distinguish verified findings from hypotheses.

## 8. Final verification

After installation:

1. List every installed plugin.
2. Verify every skill is discoverable by Claude Code.
3. Verify every configured MCP server.
4. Run available tool diagnostics.
5. Verify required development dependencies.
6. Run a basic C++ compilation test.
7. Check for duplicate or conflicting configurations.
8. Report all failures and missing prerequisites.

Create a final report:

docs/INSTALLATION_REPORT.md

Use these statuses:
- INSTALLED AND VERIFIED
- INSTALLED BUT NOT VERIFIED
- BLOCKED BY PREREQUISITE
- NOT INSTALLED
- NOT REQUIRED

## 9. Completion requirements

Do not claim completion merely because installation commands were executed.

Only report DONE when the relevant components have actually passed verification.

Do not begin reverse engineering or modifying game content during this assignment.

First finish the toolkit installation, document the results and present a concise summary of what is ready for Phase 0.

Work autonomously where safe. Ask for permission whenever an operation requires elevated privileges, changes system-wide settings, or requires a consequential security decision.