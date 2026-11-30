"""Blueprint read tools that leave the Blueprint package unmodified."""

import unreal

import toolset_registry
from editor_toolset.toolsets import blueprint_dsl
from editor_toolset.toolsets.blueprint import BlueprintTools


@unreal.uclass()
class AgentBlueprintReadTools(unreal.ToolsetDefinition):
    """Reads Blueprint graphs without marking their packages as modified."""

    @toolset_registry.tool_call
    @staticmethod
    def read_graph_dsl_unmodified(graph: unreal.EdGraph) -> str:
        """Reads a Blueprint graph as a DSL script without marking the Blueprint as modified.

        Uses the syntax of BlueprintTools.read_graph_dsl, but never creates nodes in
        the graph, so the Blueprint package stays unmodified. In exchange, some
        node type_ids come out without their category ('|Name' instead of
        'Category|Name'), and trailing call arguments equal to their defaults are
        not omitted. Use it to read a graph, not to feed write_graph_dsl as-is;
        use BlueprintTools.read_graph_dsl for a script to edit and write back.

        Args:
            graph: The graph to read.

        Returns:
            An S-expression DSL script representing the graph's logic.
        """
        decompiler = blueprint_dsl.Decompiler(
            graph,
            BlueprintTools._get_node_info,
            lambda g: BlueprintTools.find_nodes(g),
        )
        with toolset_registry.tool_raising_exceptions():
            return decompiler.decompile()
