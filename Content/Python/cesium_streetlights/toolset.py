import unreal

import toolset_registry


@unreal.uclass()
class CesiumStreetlightsTools(unreal.ToolsetDefinition):
    """Bakes streetlights along the roads of an area into a CesiumStreetlightsBakedData asset, which
    CesiumStreetlightsVolume actors then display. Covers the bake options, running a bake and its outcome."""

    @toolset_registry.tool_call
    @staticmethod
    def get_bake_options() -> unreal.Object:
        """Returns the object whose properties are what bake bakes, where and into which asset.

        Returns:
            The bake options, which the baker window of the editor also edits.
        """
        return unreal.CesiumStreetlightsBakerLibrary.get_bake_options()

    @toolset_registry.tool_call
    @staticmethod
    def get_bake_problem() -> str:
        """Returns what keeps the bake options from being baked.

        Returns:
            The problem, worded for a person. Empty when the options can be baked.
        """
        return unreal.CesiumStreetlightsBakerLibrary.get_bake_problem()

    @toolset_registry.tool_call
    @staticmethod
    def bake() -> None:
        """Bakes the bake options, replacing the bake in progress, if any.

        Returns once the roads are read and the streetlights placed, which can take minutes for a
        downloading data source. Ground heights are then sampled in the background, until
        is_baking returns False. Raises if the options cannot be baked or no streetlight was placed.
        """
        library = unreal.CesiumStreetlightsBakerLibrary
        problem = library.get_bake_problem()
        if problem:
            raise ValueError(problem)

        library.bake()
        if not library.is_baking() and not library.did_last_bake_succeed():
            raise RuntimeError(library.get_last_bake_result())

    @toolset_registry.tool_call
    @staticmethod
    def is_baking() -> bool:
        """Returns whether a bake is in progress."""
        return unreal.CesiumStreetlightsBakerLibrary.is_baking()

    @toolset_registry.tool_call
    @staticmethod
    def cancel_bake() -> None:
        """Cancels the bake in progress, if any. The baked data keeps the streetlights sampled so far."""
        unreal.CesiumStreetlightsBakerLibrary.cancel_bake()

    @toolset_registry.tool_call
    @staticmethod
    def get_bake_result() -> str:
        """Returns how the last bake ended. Raises with the reason if it failed or was cancelled.

        Returns:
            The count of baked streetlights and of those left out, as a sentence. Empty before the
            first bake of the session and while one is in progress.
        """
        library = unreal.CesiumStreetlightsBakerLibrary
        result = library.get_last_bake_result()
        if result and not library.did_last_bake_succeed():
            raise RuntimeError(result)
        return result
