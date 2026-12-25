// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of the project data collector (utils/vpc/baseprojectdatacollector.cpp)
// which generators derive from.

#include <gtest/gtest.h>

#include "utils/vpc/vpc.h"
#include "utils/vpc/baseprojectdatacollector.h"

namespace {

const char *g_relevant_property_names[] = {
    g_pOption_AdditionalProjectDependencies,
};
CRelevantPropertyNames g_relevant_properties = {
    g_relevant_property_names, V_ARRAYSIZE(g_relevant_property_names)};

class TestCollector final : public CBaseProjectDataCollector {
 public:
  TestCollector() : CBaseProjectDataCollector(&g_relevant_properties) {}

  const char *GetProjectFileExtension() override { return "test"; }

  void SetAdditionalProjectDependencies(const char *config_name,
                                        const char *value) {
    m_BaseConfigData.GetOrCreateConfig(config_name, nullptr)
        ->m_pKV->SetString(g_pOption_AdditionalProjectDependencies, value);
  }
};

// dimhotepus: One collector for several projects (as the Visual Studio
// generator does): a project does not see the data of the one before it.
TEST(BaseProjectDataCollector, ProjectsDoNotShareData) {
  TestCollector collector;

  collector.StartProject();
  collector.SetAdditionalProjectDependencies("debug", " launcher_main ;newdat");
  collector.SetAdditionalProjectDependencies("release", "Launcher_Main;;tier0");
  ASSERT_TRUE(collector.StartFile("first.cpp", false));
  collector.EndFile();

  CUtlVector<CUtlString> names;
  collector.GetAdditionalProjectDependencies(names);
  ASSERT_EQ(names.Count(), 3);
  EXPECT_STREQ(names[0].Get(), "launcher_main");
  EXPECT_STREQ(names[1].Get(), "newdat");
  EXPECT_STREQ(names[2].Get(), "tier0");
  EXPECT_EQ(collector.m_Files.Count(), 1);
  collector.EndProject();

  collector.StartProject();
  collector.GetAdditionalProjectDependencies(names);
  EXPECT_EQ(names.Count(), 0);
  EXPECT_EQ(collector.m_Files.Count(), 0);
  EXPECT_EQ(collector.m_BaseConfigData.m_Configurations.Count(), 0);
  // StartProject pushes the base data once, not once per project.
  EXPECT_EQ(collector.m_CurFileConfig.Count(), 1);
  EXPECT_EQ(collector.m_CurSpecificConfig.Count(), 1);
  collector.EndProject();
}

}  // namespace
