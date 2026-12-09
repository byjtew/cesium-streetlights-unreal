import unreal

from toolset_registry.tests.toolset_testcase import ToolCallTestCase
from cesium_streetlights.toolset import CesiumStreetlightsTools


class CesiumStreetlightsToolsTestCase(ToolCallTestCase):
    """Test CesiumStreetlightsTools toolset, on the paths that need neither a level nor a network."""

    def setUp(self):
        super().setUp()
        self.options = CesiumStreetlightsTools.get_bake_options()
        self.data_source = self.options.get_editor_property('data_source')

    def tearDown(self):
        self.options.set_editor_property('data_source', self.data_source)
        super().tearDown()

    def test_get_bake_options(self):
        """The options are the ones the baker reads."""
        self.assertEqual(self.options, unreal.CesiumStreetlightsBakerLibrary.get_bake_options())

    def test_get_bake_problem_without_data_source(self):
        """Options without a data source cannot be baked."""
        self.options.set_editor_property('data_source', None)
        self.assertNotEqual(CesiumStreetlightsTools.get_bake_problem(), '')

    def test_bake_raises_on_problem(self):
        """Options that cannot be baked are refused, and start no bake."""
        self.options.set_editor_property('data_source', None)
        with self.assertToolRaisesRuntimeError():
            CesiumStreetlightsTools.bake()
        self.assertFalse(CesiumStreetlightsTools.is_baking())

    def test_cancel_bake_when_idle(self):
        """Cancelling without a bake in progress does nothing."""
        CesiumStreetlightsTools.cancel_bake()
        self.assertFalse(CesiumStreetlightsTools.is_baking())
