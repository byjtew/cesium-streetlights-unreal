import importlib.util

import unreal

# The toolset is for AI agents: it needs the ToolsetRegistry plugin, which a project may not enable
if importlib.util.find_spec('toolset_registry') and hasattr(unreal, 'ToolsetDefinition'):
    from toolset_registry.registration import Registration

    from cesium_streetlights import tests
    from cesium_streetlights.toolset import CesiumStreetlightsTools

    _registration = Registration([CesiumStreetlightsTools])
    _registration.register()

    tests._test_runner = unreal.PythonTestRunner.create(
        'AI.Toolsets.CesiumStreetlights',
        unreal.PythonTestRunnerSearchOptions(root_module=tests.__name__))
