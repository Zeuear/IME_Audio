#include <gtest/gtest.h>
#include "services/call/VirtualCable.h"

TEST(VirtualCable, PrefersCableOverVoicemeeter)
{
    const VirtualCable c = findVirtualCable(
        { "Voicemeeter Input (VB-Audio Voicemeeter VAIO)", "CABLE Input (VB-Audio Virtual Cable)" },
        { "Voicemeeter Out B1 (VB-Audio Voicemeeter VAIO)", "CABLE Output (VB-Audio Virtual Cable)" });
    EXPECT_EQ(c.playback, "CABLE Input (VB-Audio Virtual Cable)");
    EXPECT_EQ(c.capture, "CABLE Output (VB-Audio Virtual Cable)");
}

TEST(VirtualCable, FallsBackToVoicemeeter)
{
    const VirtualCable c = findVirtualCable(
        { "Speakers", "VoiceMeeter Input (VB-Audio VoiceMeeter VAIO)" },
        { "VoiceMeeter Output (VB-Audio VoiceMeeter VAIO)" });
    EXPECT_TRUE(c.isValid());
}

TEST(VirtualCable, NoneInstalled)
{
    EXPECT_FALSE(findVirtualCable({ "Speakers" }, { "Microphone" }).isValid());
    EXPECT_FALSE(isVirtualCableDevice("Microphone (USB Audio)"));
}

TEST(AudioPreset, ResolvesDevices)
{
    const QStringList outputs{ "CABLE Input (VB-Audio Virtual Cable)", "Speaker (Realtek)",
                               "Voicemeeter Input (VB-Audio Voicemeeter VAIO)", "Headphone (Realtek)" };
    const QStringList inputs{ "CABLE Output (VB-Audio Virtual Cable)", "Headset Microphone (Realtek)",
                              "Voicemeeter Out B2 (VB-Audio Voicemeeter VAIO)", "Mic Array" };

    const auto normal = resolveAudioPreset(AudioPreset::Normal, outputs, inputs, "Mic Array");
    EXPECT_EQ(normal.output, "Headphone (Realtek)");
    EXPECT_EQ(normal.input, "Mic Array");

    const auto cable = resolveAudioPreset(AudioPreset::Cable, outputs, inputs, {});
    EXPECT_EQ(cable.output, "Headphone (Realtek)");
    EXPECT_EQ(cable.input, "CABLE Output (VB-Audio Virtual Cable)");

    const auto vm = resolveAudioPreset(AudioPreset::Voicemeeter, outputs, inputs, {});
    EXPECT_EQ(vm.output, "Voicemeeter Input (VB-Audio Voicemeeter VAIO)");
    EXPECT_EQ(vm.input, "Voicemeeter Out B2 (VB-Audio Voicemeeter VAIO)");

    EXPECT_TRUE(resolveAudioPreset(AudioPreset::Cable, { "Speaker" }, { "Mic" }, {}).input.isEmpty());
}

TEST(AudioPresetTest, VoicemeeterPrefersB1WhateverTheEnumerationOrder) {
    const auto d = resolveAudioPreset(AudioPreset::Voicemeeter, { "Voicemeeter Input (VB-Audio Voicemeeter VAIO)" },
                                      { "Voicemeeter Out B2 (VB-Audio Voicemeeter VAIO)",
                                        "Voicemeeter Out B1 (VB-Audio Voicemeeter VAIO)" }, {});
    EXPECT_EQ(d.input, QStringLiteral("Voicemeeter Out B1 (VB-Audio Voicemeeter VAIO)"));
}
