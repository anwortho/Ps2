#pragma once

#include "mods/IMod.h"

class EntityPlayer;
class World;

// Built-in gameplay module adding modern Mojang-style items & mechanics:
// - Mace (ID 2055): falling smash scaling with height + speed, launches player skyward
// - Wind Charge (ID 2056 / L1+R1): upward/forward burst, mob knockback, fall reset
// - Elytra (ID 2057 / hold X in air): smooth gliding with zero fall damage
// - Firework Rocket (ID 2058 / L1+R1 while gliding): high-speed Elytra boost
// - Spear (Copper & Netherite): attack = forward lunge; hold R2 = extended lance stance
// Full independent Player 1 & Player 2 (Split-Screen) support with zero extra VRAM.
class ModernCombatMod : public IMod
{
public:
    ModernCombatMod();
    ~ModernCombatMod() override = default;

    std::string getId() const override { return "moderncombat"; }
    std::string getName() const override { return "Modern Combat & Elytra"; }
    std::string getVersion() const override { return "v3.0"; }
    std::string getDescription() const override { return "Mace, Wind Charge, Elytra, Firework & Spear (P1/P2 Split-Screen)"; }
    std::string getAuthor() const override { return "OptiCraft Custom"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool enabled) override;

    void onInit(Minecraft *mc) override;
    void onTick() override;
    void onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick) override;

private:
    struct PlayerState
    {
        bool windComboWasPressed = false;
        bool wasGliding = false;
        bool maceTriggeredThisFall = false;
        int windCooldownTicks = 0;
        int maceCooldownTicks = 0;
        int spearHitCooldownTicks = 0;
        int spearLungeCooldownTicks = 0;
        int hudBannerTicks = 0;
        const char *hudBannerText = nullptr;

        void reset()
        {
            windComboWasPressed = false;
            wasGliding = false;
            maceTriggeredThisFall = false;
            windCooldownTicks = 0;
            maceCooldownTicks = 0;
            spearHitCooldownTicks = 0;
            spearLungeCooldownTicks = 0;
            hudBannerTicks = 0;
            hudBannerText = nullptr;
        }
    };

    void updatePlayer(int index, EntityPlayer *player, World *world);
    void triggerWindCharge(PlayerState &state, EntityPlayer *player, World *world, bool isGliding, bool consumeItem);
    void triggerMaceSmash(PlayerState &state, EntityPlayer *player, World *world);
    void updateElytraGlide(PlayerState &state, EntityPlayer *player, bool glideHeld, bool wearingElytra);
    void updateSpearMechanics(PlayerState &state, EntityPlayer *player, World *world, bool attackSwing, bool useHeld);

    Minecraft *m_mc;
    bool m_enabled;
    PlayerState m_states[2]; // 0 = Player 1, 1 = Player 2 (split-screen)
};
