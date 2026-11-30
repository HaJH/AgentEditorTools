"""Python toolsets of the AgentEditorTools plugin."""

import unreal


def register_toolsets() -> bool:
    """Registers the plugin's Python toolsets with the toolset registry.

    Returns:
        False when the ToolsetRegistry or EditorToolset plugin is not enabled or
        the registry is not available; the toolsets are then left unregistered.
    """
    try:
        from toolset_registry.registration import Registration
        from agent_editor_tools.blueprint_read import AgentBlueprintReadTools
    except ImportError:
        unreal.log(
            'AgentEditorTools: ToolsetRegistry or EditorToolset is not enabled; '
            'Python toolsets are not registered.')
        return False
    return Registration([AgentBlueprintReadTools]).register()
