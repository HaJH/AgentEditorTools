// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "AgentEditorToolset.generated.h"

UCLASS()
class UAgentEditorToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/** Imports graph text from the file at an absolute path into a material, a material function or a Niagara script graph in one call, without opening an asset editor, and returns the result as JSON.
	 * AssetPath takes an object path (/Game/Dir/M.M) or a package path (/Game/Dir/M). A Niagara scratch pad script takes its full subobject path: /Game/Dir/NS_A.NS_A:ScratchModule for one in a system; for one in an emitter the emitter and its scratch pad container sit between the asset and the script.
	 * Refuses to change the asset while an asset editor for it is open; for a Niagara scratch pad that is the editor of the system or emitter that holds it.
	 * Result fields: bSucceeded, asset, createdNodes (names of the created expressions for a material, of the created nodes for a Niagara script), bSaved, diagnostics[{kind, detail}].
	 * Material and material function: the file is material editor T3D (what Ctrl+C in the material editor writes). When bReplace is true, deletes every existing expression before importing. When bSave is true, saves only that one asset.
	 * When bReplace replaces a material function, each imported function input or output keeps the id of the previous one with the same name, so function calls keep their connections; a previous name the text lacks is reported as UnmatchedFunctionIO.
	 * Expressions or comments the asset still lists but that no longer exist are dropped before the import and reported as MissingEntries; the nodes they stood for were already lost.
	 * When bReplace deletes expressions or comments that the engine holds in the root set (assets loaded during editor startup), they are removed from the root set before deletion and reported once as ReleasedFromRoot with the asset path and the numbers of expressions and comments.
	 * Niagara script: the target must be a module, dynamic input or function script (a script asset or a scratch pad of a system or emitter) whose graph has exactly one output node; anything else is UnsupportedAsset.
	 * The file is the Niagara clipboard wrapper that Ctrl+C in a script graph writes: a NiagaraClipboardContent object whose ExportedNodes holds the Base64 of the node text, with optional ScriptVariables. Bare node text is rejected as NotNiagaraClipboard.
	 * An output node is never copied by the editor, so to connect the imported nodes to the graph's output, add a NiagaraNodeOutput block to the node text before encoding it: each of its pins names an output pin of the target's output node and links (LinkedTo) to imported pins. Without the block the imported nodes stay unconnected and NoRoot is reported.
	 * When bReplace is true, deletes every node except the output node. When appending, a function call with the same name as an existing one, or a parameter input with the same name but a different type as an existing one, is NameConflict; a function call that propagates static switch parameters is PropagatedStaticSwitch. Both are checked on a copy, so the script is not changed.
	 * A script variable in the wrapper whose name the graph already has is not imported; when its change id differs it is reported as ScriptVariableKept.
	 * After the import the tool does what Apply in the editor does: it refreshes the nodes that call the script, compiles the script, compiles every script that calls it (directly or through other function calls) and every loaded system whose emitters call it, waiting for those systems to finish. When bSave is true, saves only the package of the system, emitter or script asset that holds the script.
	 * bSucceeded tells whether the import succeeded. UnmatchedRootPin, UnmatchedFunctionIO, NoRoot, CompileError, MissingEntries, ReleasedFromRoot and ScriptVariableKept are warnings: they appear in diagnostics but do not fail the import. CompileError names each script that failed to compile with its error messages.
	 * diagnostics[].kind is one of: AssetNotFound, UnsupportedAsset, EditorOpen, FileReadFailed, EmptyImport, RootInFunction, UnmatchedRootPin, UnmatchedFunctionIO, NoRoot, CompileError, SaveFailed, MissingEntries, ReleasedFromRoot, NotNiagaraClipboard, NameConflict, PropagatedStaticSwitch, ScriptVariableKept. */
	UFUNCTION(meta = (AICallable), Category = "AgentEditorTools")
	static FString ImportGraph(const FString& AssetPath, const FString& T3DFilePath, bool bReplace, bool bSave = true);

	/** Applies the target state of one material instance constant, read from a JSON file at an absolute path, in one call, and returns the result as JSON.
	 * The file is one object: {"label": string, "instance": object path of the instance, "parent": object path of the parent material (only used when the instance is created; may be omitted otherwise), "create": bool (whether a missing instance may be created), "writes": [...]}.
	 * Each write is {"name": parameter name, "kind": "switch" | "scalar" | "vector" | "texture", "value": ...}; the value is a bool for switch, a number for scalar, an array of four numbers [r, g, b, a] for vector and a texture object path for texture.
	 * A texture write may add "samplers": an object whose keys are sampler types (EMaterialSamplerType names without the SAMPLERTYPE_ prefix: Color, Grayscale, Alpha, Normal, Masks, DistanceFieldFont, LinearColor, LinearGrayscale, Data, External, VirtualColor, VirtualGrayscale, VirtualAlpha, VirtualNormal, VirtualMasks, VirtualLinearColor, VirtualLinearGrayscale) and whose values name the static switch that makes the parameter read through that sampler, or null for the sampler it reads with every listed switch off.
	 * The texture's sampler type is the engine's default sampler for it (compression, sRGB, virtual texturing). Every switch listed in samplers is set by the tool: the one for the texture's sampler type is turned on and the others are turned off (all off when that type maps to null). These sampler switch values are written after all writes and win over a write of the same switch. A texture write without samplers does not look at samplers.
	 * Only global parameters are read and written; material layer parameters are not supported.
	 * Order: check everything, then (only when bWrite is true and the check found no problem) create the instance under the parent if it is missing, clear every override on it, write the values in the listed order without updating the instance per value, write the sampler switches, update the instance once, and save only that instance's package. Shader compilation is not waited for.
	 * The check collects every problem before returning. Parameter names are looked up on the instance when it exists, otherwise on the parent. When the check reports any diagnostic nothing is created, changed or saved.
	 * bWrite false only checks: nothing is created, changed or saved even when the check finds no problem, and bCreated, bWritten and bSaved are false. Use it to check many state files before writing any of them.
	 * Result fields: bSucceeded (no diagnostics), label, instance, bCreated, bWritten, writes (number of writes applied; 0 when nothing was written), samplerSwitches (sampler switches turned on; switches turned off are not listed; empty when nothing was written), bSaved, diagnostics[{kind, detail}].
	 * diagnostics[].kind is one of: FileReadFailed (the file cannot be read), InvalidState (the JSON does not have the shape above: missing key, unknown kind, value of the wrong type, unknown sampler type, samplers on a non-texture write, instance that is not an asset path), InstanceNotFound (the instance is missing and create is false), ParentNotFound (the instance is missing and the parent is missing or not a material), NotAnInstance (the instance path holds an asset that is not a material instance constant), EditorOpen (an asset editor for the instance is open; close it first), UnknownParameter (the name is not a global parameter of that kind), TextureNotFound, UnsupportedSampler (the texture's sampler type is not a key of samplers), SamplerSwitchNotFound (a switch named in samplers is not a static switch parameter), SamplerConflict (two texture writes need the same sampler switch on and off), CreateFailed, SaveFailed. */
	UFUNCTION(meta = (AICallable), Category = "AgentEditorTools")
	static FString ApplyMaterialInstanceState(const FString& StateFilePath, bool bWrite);

	/** Builds one widget animation of a widget blueprint from a state file at an absolute path in one call, and returns the result as JSON. ReadWidgetAnimationState writes the same format, so an animation tuned in the editor can be read, edited and written back.
	 * The file is one object: {"label": string, "widgetBlueprint": object path of the widget blueprint, "animation": animation name, "create": bool (whether a missing animation may be created), "displayRate": frames per second (a positive whole number), "length": seconds (the playback range is [0, length]), "tracks": [...]}.
	 * Times are seconds, rounded to the movie scene's tick resolution when written. A key is {"time", "value", "interp"}; interp is "constant", "linear" or "cubic" (default cubic). A cubic key also takes "tangentMode" ("auto" (default), "smartAuto", "user", "break") and "arriveTangent"/"leaveTangent" (value change per second); auto and smartAuto tangents are recomputed. Tangent keys on a non-cubic key are InvalidState.
	 * Each track is {"widget": name of a widget in the widget tree, or the widget blueprint's own asset name for the user widget itself, "kind": ..., optional "range": {...}, kind-specific keys}. Each track becomes one section.
	 * "range" is the section's range: optional "start" and "end" in seconds (a missing side is open; no range at all is infinite). The default is start included and end excluded; "startExclusive": true excludes the start and "endInclusive": true includes the end, and each needs its side's value. An empty range (also one that becomes empty once rounded to ticks) is InvalidState.
	 * kind is one of: "opacity" ({"keys": [...]}, animates RenderOpacity), "renderTransform" ({"channels": {...}} with translationX, translationY, rotation, scaleX, scaleY, shearX, shearY; only the listed channels are enabled), "color" ({"property": a FLinearColor or FSlateColor property, "channels": {...}} with r, g, b, a), "margin" ({"property": a FMargin property, "channels": {...}} with left, top, right, bottom), "materialParameter" ({"brush": [brush property path], "scalars": {parameter: keys}, "colors": {parameter: {"r", "g", "b", "a": keys}}}; parameters are global scalar and vector parameters of the brush's material).
	 * Order: parse, check the target, check everything, then (only when bWrite is true and no error was found) rebuild the animation, compile the widget blueprint and save only its package.
	 * Rebuilding replaces the whole animation: a missing animation is created; an existing one keeps its object (so graph references and BindWidgetAnim links survive) and gets a new movie scene with only the tracks in the file.
	 * Refuses to change the widget blueprint while an asset editor for it is open (EditorOpen). An existing animation with a track this tool cannot express (an unsupported track kind, a track without a widget binding, a slot binding, a track with more than one section, a section with an empty range) is refused with UnsupportedTrack, so nothing made in the editor is silently dropped.
	 * bWrite false only checks: nothing is created, changed or saved, and bCreated, bWritten and bSaved are false.
	 * Result fields: bSucceeded (no error-level diagnostic; warnings alone still succeed and write when bWrite is true), label, widgetBlueprint, animation, bCreated, bWritten, tracks (number of tracks written; 0 when nothing was written), bSaved, diagnostics[{kind, detail}].
	 * diagnostics[].kind is one of: FileReadFailed, InvalidState (the JSON does not have the shape above, or displayRate or length is not positive), BlueprintNotFound, NotAWidgetBlueprint, EditorOpen, AnimationNotFound (missing and create is false), InvalidAnimationName (a new name the editor would refuse), WidgetNotFound, PropertyNotFound, PropertyTypeMismatch, BrushMaterialNotFound, UnknownMaterialParameter, KeyOutOfRange (a key outside [0, length]), DuplicateTrack (two tracks on the same widget and target), UnsupportedTrack, SaveFailed, CompileError (warning, with the compiler messages; the blueprint is still saved), MissingBoundAnimation (warning: a required BindWidgetAnim animation of the native parent class is still missing). */
	UFUNCTION(meta = (AICallable), Category = "AgentEditorTools")
	static FString ApplyWidgetAnimationState(const FString& StateFilePath, bool bWrite);

	/** Writes one widget animation to a state file at an absolute path in the format ApplyWidgetAnimationState takes, and returns the result as JSON.
	 * WidgetBlueprint takes an object path or a package path; Animation is the animation name. The file gets create false and an empty label; cubic keys always carry tangentMode and both tangents, and a section with a closed side carries range.
	 * Only supported tracks are written; each track left out is reported as an UnsupportedTrack warning, and writing the file back is then refused for the same reason. The asset is not changed or marked as modified, and it is read even while its editor is open.
	 * Result fields: bSucceeded (no error-level diagnostic), widgetBlueprint, animation, outFile, tracks (number of tracks written to the file), diagnostics[{kind, detail}].
	 * diagnostics[].kind is one of: BlueprintNotFound, NotAWidgetBlueprint, AnimationNotFound, UnsupportedTrack (warning), FileWriteFailed. */
	UFUNCTION(meta = (AICallable), Category = "AgentEditorTools")
	static FString ReadWidgetAnimationState(const FString& WidgetBlueprint, const FString& Animation, const FString& OutFilePath);
};
