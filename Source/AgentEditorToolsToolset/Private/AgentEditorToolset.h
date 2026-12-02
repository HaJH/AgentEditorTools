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
};
