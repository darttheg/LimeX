## Lime Engine for Visual Studio Code
A powerful Visual Studio Code extension for Lime projects that cleanly embeds autocompletion and build/run/package commands. Stress free creation!

## Dependencies
**lua-language-server** (`sumneko.lua`) is required in patching Lime completions. This extension can be found on the Visual Studio Code extensions marketplace.

## Getting Started
(To be added)

## Running Your Project
To run your Lime application, it must be successfully built. Every Lime project requires:
- A main.lua entry point
- Required .dlls (*LimeEngine.dll...*)

Running **Lime: Run** will run your project, without embedding any Lua code. 

## Shipping
Shipping your Lime application is as simple as this:
- Add extensions or specific files/directories to the .ignore file in your project root.
- Run **Lime:: Package Project**. It will create a new directory, ./bin, and copy files (filtered with .ignore) there.
- Zip ./bin and release!

## Help

| Command | Action |
| ----- | ----- |
| **Lime: Run** | Runs your project. |
| **Lime: Package Project** | Packages your application into ./bin. See `Shipping`. |
| **Lime: Create New Project** | Creates a new project. |