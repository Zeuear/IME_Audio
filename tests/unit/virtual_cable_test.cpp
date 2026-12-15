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
