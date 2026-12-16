"""Host-side synthetic registry regression; no target executable or Vulkan ICD."""
import sys
sys.dont_write_bytecode = True
import importlib.util
from pathlib import Path
import unittest
import xml.etree.ElementTree as ET

spec = importlib.util.spec_from_file_location("feature_map", Path(__file__).resolve().parents[1] / "generate_device_feature_map.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class FeatureMapTest(unittest.TestCase):
    def test_exact_records_boolean_members_and_api_filter(self):
        root = ET.fromstring("""<registry><types>
          <type name="VkPhysicalDeviceFeatures"><member><type>VkBool32</type><name>robustBufferAccess</name></member>
            <member api="vulkansc"><type>VkBool32</type><name>scOnly</name></member></type>
          <type name="VkPhysicalDeviceVulkan11Features" api="vulkansc"><member><type>VkBool32</type><name>wrongRecord</name></member></type>
          <type name="VkPhysicalDeviceVulkan11Features" api="vulkan">
            <member><type>VkStructureType</type><name>sType</name></member>
            <member><type>void</type><name>pNext</name></member>
            <member api="vulkan,vulkansc"><type>VkBool32</type><name>shaderDrawParameters</name></member>
            <member><type>uint32_t</type><name>notAFeature</name></member></type>
          <type name="VkPhysicalDeviceVulkan12Features"><member><type>VkBool32</type><name>notTypedYet</name></member></type>
          <type name="VkPhysicalDeviceVulkan13Features"><member><type>VkBool32</type><name>dynamicRendering</name></member></type>
        </types></registry>""")
        expected = "#ifdef VKW_DUMP_FEATURES\nVKW_FEATURE_ENTRY(robustBufferAccess)\n#endif\n"
        expected += "#ifdef VKW_DUMP_VULKAN11_FEATURES\nVKW_FEATURE_ENTRY(shaderDrawParameters)\n#endif\n"
        expected += "#ifdef VKW_DUMP_VULKAN13_FEATURES\nVKW_FEATURE_ENTRY(dynamicRendering)\n#endif\n"
        self.assertEqual(module.generate(root), expected)
        self.assertEqual(module.generate(root), module.generate(root))

    def test_optional_records_remain_empty_and_guarded(self):
        root = ET.fromstring('<registry><types><type name="VkPhysicalDeviceFeatures"/></types></registry>')
        self.assertIn("#ifdef VKW_DUMP_VULKAN11_FEATURES\n#endif", module.generate(root))
        self.assertIn("#ifdef VKW_DUMP_VULKAN13_FEATURES\n#endif", module.generate(root))

    def test_missing_core_record_is_actionable(self):
        with self.assertRaisesRegex(ValueError, "Missing VkPhysicalDeviceFeatures"):
            module.generate(ET.fromstring("<registry><types/></registry>"))


if __name__ == "__main__":
    unittest.main()
