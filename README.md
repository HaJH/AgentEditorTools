# AgentEditorTools

An Unreal Engine editor plugin that lets AI agents edit assets without driving the editor UI. Agents that share one running editor through MCP otherwise fight over keyboard focus, the clipboard and the mouse cursor, and a modal dialog opened by one of them stops every other agent's calls.

## Who it is for

The primary user is an AI agent. The same functions are planned to be callable by people from Blueprint and Python, but there is no dedicated UI.

Planned features:

- Material graph import: pastes material editor text (T3D) into a material or material function in one synchronous call, without opening the asset editor, and returns a result with diagnostics.
- Niagara script graph import: the same tool pastes the Niagara script graph clipboard text into a module, dynamic input or function script, either a script asset or a scratch pad of a system or emitter, without opening the asset editor. An optional output node block in the text connects the pasted nodes to the graph's output. Afterwards it does what Apply in the editor does: it refreshes the nodes that call the script and recompiles the script, the scripts that call it and the loaded systems that use it, reporting compile errors as warnings.
- Material instance state: applies the target state of one material instance constant, read from a JSON file, in one call. It checks every parameter name, texture and texture sampler switch first and writes nothing when anything is wrong; otherwise it creates the instance if needed, clears its overrides, writes every value without per-value updates, sets the sampler switch each texture needs, updates the instance once and saves it. Writing static switches one at a time through the editor's setters recompiles the parent material per switch; this tool avoids that cost.
- Widget animation state: builds one animation of a widget blueprint from a JSON state file in one call (opacity, render transform, color, margin and brush material parameter tracks, with keys, interpolation, tangents and section ranges), and reads an existing animation back into the same format so an animation tuned in the UMG editor can be edited and written again. It checks everything first and changes nothing when anything is wrong, keeps the animation object when rebuilding it, refuses animations holding tracks it cannot express, then compiles and saves the widget blueprint.
- Modal dialog log: records which modal dialogs open and close to a JSON Lines file under the project's `Saved` directory, so an agent whose calls stopped responding can read what is blocking the editor. It records only; it never answers a dialog.

Planned entry points, all sharing one core:

- An MCP toolset (requires the engine's experimental `ToolsetRegistry` plugin; the rest of the plugin loads without it)
- A Blueprint function library (Blueprint and Python, including headless `-run=pythonscript`)

## Status

Under development. This version is a skeleton: the modules load but provide no functionality yet.

## License

MIT. See [LICENSE](LICENSE).
