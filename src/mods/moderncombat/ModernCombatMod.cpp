#include "mods/moderncombat/ModernCombatMod.h"

#include "Minecraft.h"
#include "net/minecraft/src/AxisAlignedBB.h"
#include "net/minecraft/src/DamageSource.h"
#include "net/minecraft/src/EntityLiving.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiIngame.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemAxe.h"
#include "net/minecraft/src/ItemSpear.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/World.h"

#if PLATFORM_PS2
#include "ps2/input/Ps2PadState.h"
#endif

#if !PLATFORM_PS2 && !PLATFORM_WII
#include "lwjgl/Keyboard.h"
#endif

#include <cmath>
#include <vector>

namespace
{
constexpr float kDegToRad = 0.0174532925f;
constexpr int kWindCooldownMax = 14;       // ~0.7s
constexpr int kMaceCooldownMax = 12;       // ~0.6s
constexpr int kSpearLungeCooldownMax = 10; // ~0.5s
constexpr int kHudBannerDuration = 35;     // ~1.75s

// Shifted item IDs (256 + NewFeatures internal ID)
constexpr int kMaceItemId = 256 + 2055;
constexpr int kWindChargeItemId = 256 + 2056;
constexpr int kElytraItemId = 256 + 2057;
constexpr int kFireworkItemId = 256 + 2058;

bool isMaceOrHeavy(ItemStack *stack, bool &isRealMace)
{
    isRealMace = false;
    if (stack == nullptr || stack->itemID <= 0)
        return false;
    if (stack->itemID == kMaceItemId)
    {
        isRealMace = true;
        return true;
    }
    Item *item = stack->getItem();
    if (item == nullptr)
        return false;
    return dynamic_cast<ItemAxe *>(item) != nullptr ||
           dynamic_cast<ItemSpear *>(item) != nullptr;
}

bool isWearingElytra(EntityPlayer *player)
{
    if (player == nullptr || player->inventory == nullptr)
        return false;
    // Armor slot 2 is chestplate in Minecraft 1.2.5
    ItemStack *chest = player->inventory->armorInventory[2];
    return chest != nullptr && chest->itemID == kElytraItemId;
}

void consumeOneHeld(EntityPlayer *player)
{
    if (player == nullptr || player->inventory == nullptr || player->capabilities.isCreativeMode)
        return;
    ItemStack *held = player->getCurrentEquippedItem();
    if (held == nullptr)
        return;
    held->stackSize -= 1;
    if (held->stackSize <= 0)
        player->inventory->setInventorySlotContents(player->inventory->currentItem, nullptr);
}
} // namespace

ModernCombatMod::ModernCombatMod()
    : m_mc(nullptr)
    , m_enabled(true)
{
    m_states[0].reset();
    m_states[1].reset();
}

void ModernCombatMod::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!enabled)
    {
        m_states[0].reset();
        m_states[1].reset();
    }
}

void ModernCombatMod::onInit(Minecraft *mc)
{
    m_mc = mc;
    m_states[0].reset();
    m_states[1].reset();
}

void ModernCombatMod::triggerWindCharge(PlayerState &state, EntityPlayer *player, World *world,
                                        bool isGliding, bool consumeItem)
{
    const float yawRad = player->rotationYaw * kDegToRad;
    const float pitchRad = player->rotationPitch * kDegToRad;
    const float cosPitch = std::cos(pitchRad);

    const float dirX = -std::sin(yawRad) * cosPitch;
    const float dirY = -std::sin(pitchRad);
    const float dirZ =  std::cos(yawRad) * cosPitch;

    if (isGliding)
    {
        // Firework / Wind Elytra Rocket Boost along look vector
        const float boost = 1.28f;
        player->motionX = dirX * boost;
        player->motionY = dirY * boost + 0.22f;
        player->motionZ = dirZ * boost;
        state.hudBannerText = "\xc2\xa7" "b[Firework Boost!]";
    }
    else
    {
        // High upward Wind Charge launch for Mace combos + safe fall reset
        const float speed = 0.85f;
        player->motionX += dirX * speed;
        player->motionZ += dirZ * speed;
        const double verticalKick = 0.88 + (dirY > 0.0f ? dirY * 0.42 : 0.0);
        if (player->motionY < verticalKick)
            player->motionY = verticalKick;
        state.hudBannerText = "\xc2\xa7" "b[Wind Charge]";
    }

    player->fallDistance = 0.0f;
    state.hudBannerTicks = kHudBannerDuration;
    state.windCooldownTicks = kWindCooldownMax;

    if (consumeItem)
        consumeOneHeld(player);

    // Push nearby living entities outward & upward
    AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(
        player->posX - 4.5, player->posY - 2.5, player->posZ - 4.5,
        player->posX + 4.5, player->posY + 3.0, player->posZ + 4.5);
    std::vector<Entity *> &entities = world->getEntitiesWithinAABBExcludingEntity(player, box);
    for (Entity *ent : entities)
    {
        EntityLiving *living = dynamic_cast<EntityLiving *>(ent);
        if (living == nullptr || living == player)
            continue;
        double dx = living->posX - player->posX;
        double dz = living->posZ - player->posZ;
        double dist = std::sqrt(dx * dx + dz * dz);
        if (dist > 0.001 && dist <= 4.5)
        {
            const double push = (1.0 - (dist / 4.5)) * 1.20 + 0.25;
            living->motionX += (dx / dist) * push;
            living->motionZ += (dz / dist) * push;
            if (living->motionY < 0.50)
                living->motionY = 0.50;
        }
    }

    if (m_mc->sndManager != nullptr)
        m_mc->sndManager->playSoundFX("random.bow", 0.9f, isGliding ? 1.45f : 1.75f);
    else
        world->playSoundAtEntity(player, "random.bow", 0.9f, 1.6f);
}

void ModernCombatMod::triggerMaceSmash(PlayerState &state, EntityPlayer *player, World *world)
{
    const float fallDist = player->fallDistance;
    if (fallDist < 1.5f)
        return;

    bool isRealMace = false;
    const bool heavyBonus = isMaceOrHeavy(player->getCurrentEquippedItem(), isRealMace);

    // Damage scales with BOTH fall height AND total speed!
    const double speed = std::sqrt(player->motionX * player->motionX +
                                   player->motionY * player->motionY +
                                   player->motionZ * player->motionZ);
    const float heightFactor = isRealMace ? 3.8f : 2.8f;
    const int bonus = isRealMace ? 8 : (heavyBonus ? 4 : 0);
    int damage = 6 + static_cast<int>(fallDist * heightFactor) + static_cast<int>(speed * 11.0) + bonus;
    if (damage > 60)
        damage = 60;

    AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(
        player->posX - 4.2, player->posY - 2.5, player->posZ - 4.2,
        player->posX + 4.2, player->posY + 2.5, player->posZ + 4.2);
    std::vector<Entity *> &entities = world->getEntitiesWithinAABBExcludingEntity(player, box);

    bool hitAny = false;
    DamageSource src = DamageSource::causePlayerDamage(player);
    for (Entity *ent : entities)
    {
        EntityLiving *living = dynamic_cast<EntityLiving *>(ent);
        if (living == nullptr || living == player)
            continue;
        double dx = living->posX - player->posX;
        double dz = living->posZ - player->posZ;
        double dist = std::sqrt(dx * dx + dz * dz);
        if (dist <= 4.2)
        {
            living->attackEntityFrom(src, damage);
            if (dist > 0.001)
            {
                living->motionX += (dx / dist) * 0.95;
                living->motionZ += (dz / dist) * 0.95;
            }
            if (living->motionY < 0.65)
                living->motionY = 0.65;
            hitAny = true;
        }
    }

    if (hitAny)
    {
        // Bounce high into the sky on Mace hit + zero fall damage!
        double launchY = (isRealMace ? 0.85 : 0.70) + static_cast<double>(fallDist) * 0.05;
        if (launchY > 1.35)
            launchY = 1.35;
        player->fallDistance = 0.0f;
        player->motionY = launchY;

        state.maceTriggeredThisFall = true;
        state.maceCooldownTicks = kMaceCooldownMax;
        state.hudBannerText = isRealMace ? "\xc2\xa7" "6[Mace Smash!]" : "\xc2\xa7" "e[Heavy Smash!]";
        state.hudBannerTicks = kHudBannerDuration;

        if (m_mc->sndManager != nullptr)
            m_mc->sndManager->playSoundFX("random.explode", 0.75f, 1.35f);
        else
            world->playSoundAtEntity(player, "random.explode", 0.75f, 1.35f);
    }
}

void ModernCombatMod::updateElytraGlide(PlayerState &state, EntityPlayer *player, bool glideHeld, bool wearingElytra)
{
    const bool wantsGlide = wearingElytra || glideHeld;
    const bool canGlide = !player->onGround && !player->isInWater() &&
                          (player->motionY < -0.06) &&
                          (state.wasGliding || player->fallDistance > 0.55f);

    if (wantsGlide && canGlide)
    {
        const float yawRad = player->rotationYaw * kDegToRad;
        const float pitchRad = player->rotationPitch * kDegToRad;
        const float cosPitch = std::cos(pitchRad);

        const float lookX = -std::sin(yawRad) * cosPitch;
        const float lookZ =  std::cos(yawRad) * cosPitch;

        const float diveFactor = std::sin(pitchRad);
        double horizSpeed = std::sqrt(player->motionX * player->motionX +
                                      player->motionZ * player->motionZ);
        double targetSpeed = 0.44 + (diveFactor > 0.0f ? diveFactor * 0.52 : 0.0);
        if (targetSpeed > 1.02)
            targetSpeed = 1.02;
        if (horizSpeed < targetSpeed)
            horizSpeed += (targetSpeed - horizSpeed) * 0.14;
        else
            horizSpeed *= 0.985;

        player->motionX = player->motionX * 0.72 + (lookX * horizSpeed) * 0.28;
        player->motionZ = player->motionZ * 0.72 + (lookZ * horizSpeed) * 0.28;

        double targetY = -0.10 - (diveFactor > 0.0f ? diveFactor * 0.28 : 0.0);
        if (diveFactor < -0.15f && horizSpeed > 0.32)
            targetY += (-diveFactor) * 0.18;
        if (player->motionY < targetY)
            player->motionY += (targetY - player->motionY) * 0.35;

        player->fallDistance = 0.0f;

        if (!state.wasGliding)
        {
            if (m_mc->sndManager != nullptr)
                m_mc->sndManager->playSoundFX("random.bow", 0.45f, 0.75f);
            state.hudBannerText = "\xc2\xa7" "a[Elytra Glide]";
            state.hudBannerTicks = 25;
        }
        state.wasGliding = true;
    }
    else
    {
        state.wasGliding = false;
    }
}

void ModernCombatMod::updateSpearMechanics(PlayerState &state, EntityPlayer *player, World *world,
                                           bool attackSwing, bool useHeld)
{
    if (state.spearHitCooldownTicks > 0)
        --state.spearHitCooldownTicks;
    if (state.spearLungeCooldownTicks > 0)
        --state.spearLungeCooldownTicks;

    ItemStack *held = player->getCurrentEquippedItem();
    if (held == nullptr || held->itemID <= 0)
        return;
    if (dynamic_cast<ItemSpear *>(held->getItem()) == nullptr)
        return;

    const float yawRad = player->rotationYaw * kDegToRad;
    const float fwdX = -std::sin(yawRad);
    const float fwdZ =  std::cos(yawRad);

    // 1. Mojang Spear ATTACK = Forward Lunge impulse!
    if (attackSwing && state.spearLungeCooldownTicks == 0)
    {
        player->motionX += fwdX * 0.62;
        player->motionZ += fwdZ * 0.62;
        if (player->onGround)
            player->motionY = 0.30;
        state.spearLungeCooldownTicks = kSpearLungeCooldownMax;
        state.hudBannerText = "\xc2\xa7" "e[Spear Lunge]";
        state.hudBannerTicks = 18;
        if (m_mc->sndManager != nullptr)
            m_mc->sndManager->playSoundFX("random.bow", 0.55f, 1.45f);
    }

    // 2. Mojang Spear USE (Hold R2) = Extended Lance stance hitting enemies ahead scaled by speed
    if (!useHeld)
        return;

    const double speed = std::sqrt(player->motionX * player->motionX +
                                   player->motionY * player->motionY +
                                   player->motionZ * player->motionZ);
    if (speed < 0.45)
    {
        player->motionX += fwdX * 0.03;
        player->motionZ += fwdZ * 0.03;
    }

    if (state.spearHitCooldownTicks > 0)
        return;

    AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(
        player->posX - 3.8, player->posY - 1.5, player->posZ - 3.8,
        player->posX + 3.8, player->posY + 2.5, player->posZ + 3.8);
    std::vector<Entity *> &entities = world->getEntitiesWithinAABBExcludingEntity(player, box);
    DamageSource src = DamageSource::causePlayerDamage(player);
    int damage = 5 + static_cast<int>(speed * 14.0);
    if (damage > 32)
        damage = 32;

    bool hit = false;
    for (Entity *ent : entities)
    {
        EntityLiving *living = dynamic_cast<EntityLiving *>(ent);
        if (living == nullptr || living == player)
            continue;
        double dx = living->posX - player->posX;
        double dz = living->posZ - player->posZ;
        double dist = std::sqrt(dx * dx + dz * dz);
        if (dist > 0.001 && dist <= 3.8)
        {
            double dot = (dx / dist) * fwdX + (dz / dist) * fwdZ;
            if (dot >= 0.35)
            {
                living->attackEntityFrom(src, damage);
                living->motionX += (dx / dist) * (0.45 + speed * 0.6);
                living->motionZ += (dz / dist) * (0.45 + speed * 0.6);
                if (living->motionY < 0.30)
                    living->motionY = 0.30;
                hit = true;
            }
        }
    }

    if (hit)
    {
        state.spearHitCooldownTicks = 8;
        state.hudBannerText = "\xc2\xa7" "e[Spear Strike!]";
        state.hudBannerTicks = 20;
        held->damageItem(1, player);
        if (m_mc->sndManager != nullptr)
            m_mc->sndManager->playSoundFX("random.bow", 0.7f, 1.35f);
    }
}

void ModernCombatMod::updatePlayer(int index, EntityPlayer *player, World *world)
{
    PlayerState &state = m_states[index];
    if (state.windCooldownTicks > 0)
        --state.windCooldownTicks;
    if (state.maceCooldownTicks > 0)
        --state.maceCooldownTicks;
    if (state.hudBannerTicks > 0)
        --state.hudBannerTicks;

    if (player == nullptr || world == nullptr)
    {
        state.reset();
        return;
    }

    if (player->onGround || player->isInWater())
        state.maceTriggeredThisFall = false;

    bool windComboNow = false;
    bool glideHeld = false;
    bool maceSlamPressed = false;
    bool useHeld = false;
    bool usePressed = false;

#if PLATFORM_PS2
    const Ps2PadSnapshot &pad = ps2PadGetSnapshot(index);
    if (pad.connected)
    {
        const unsigned short xrayMask = PS2_PAD_L1 | PS2_PAD_R1 | PS2_PAD_L2 | PS2_PAD_R2;
        const bool xrayHeld = (pad.held & xrayMask) == xrayMask;
        windComboNow = !xrayHeld && ((pad.held & (PS2_PAD_L1 | PS2_PAD_R1)) == (PS2_PAD_L1 | PS2_PAD_R1));
        glideHeld = (pad.held & PS2_PAD_CROSS) != 0;
        maceSlamPressed = !xrayHeld && ((pad.held & (PS2_PAD_L2 | PS2_PAD_R2)) == (PS2_PAD_L2 | PS2_PAD_R2));
        useHeld = (pad.held & PS2_PAD_R2) != 0 || (pad.held & PS2_PAD_L2) != 0;
        usePressed = (pad.pressed & PS2_PAD_R2) != 0 || (pad.pressed & PS2_PAD_L2) != 0;
    }
#elif !PLATFORM_WII
    if (index == 0)
    {
        windComboNow = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_G);
        glideHeld = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_SPACE);
        maceSlamPressed = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_V);
        useHeld = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F);
        usePressed = useHeld;
    }
#endif

    ItemStack *held = player->getCurrentEquippedItem();
    const int heldId = (held != nullptr) ? held->itemID : 0;
    const bool swingAttack = player->swingProgressInt == 1;

    // 1. Elytra Glide (wearing real Elytra OR holding Cross in mid-air)
    updateElytraGlide(state, player, glideHeld, isWearingElytra(player));

    // 2. Spear: Attack = Lunge, Hold R2 = Lance stance
    updateSpearMechanics(state, player, world, swingAttack, useHeld);

    // 3. Real Wind Charge (2056) or Firework Rocket (2058) item use, OR L1+R1 shortcut
    if (state.windCooldownTicks == 0)
    {
        if (usePressed && heldId == kWindChargeItemId)
            triggerWindCharge(state, player, world, state.wasGliding, true);
        else if (usePressed && heldId == kFireworkItemId && state.wasGliding)
            triggerWindCharge(state, player, world, true, true);
        else if (windComboNow && !state.windComboWasPressed)
            triggerWindCharge(state, player, world, state.wasGliding, false);
    }
    state.windComboWasPressed = windComboNow;

    // 4. Mace Smash (height + speed scaling, sky launch on hit)
    const bool fallingFast = !player->onGround && !player->isInWater() &&
                             player->motionY < -0.05 && player->fallDistance >= 1.5f;
    if (fallingFast && !state.maceTriggeredThisFall && state.maceCooldownTicks == 0 &&
        (swingAttack || maceSlamPressed))
    {
        triggerMaceSmash(state, player, world);
    }
}

void ModernCombatMod::onTick()
{
    if (!m_enabled || m_mc == nullptr || m_mc->theWorld == nullptr || m_mc->thePlayer == nullptr)
    {
        m_states[0].reset();
        m_states[1].reset();
        return;
    }

    if (m_mc->currentScreen != nullptr)
    {
        m_states[0].windComboWasPressed = false;
        m_states[1].windComboWasPressed = false;
        return;
    }

    updatePlayer(0, m_mc->thePlayer, m_mc->theWorld);

    if (m_mc->isSplitScreenActive() && m_mc->thePlayer2 != nullptr)
        updatePlayer(1, m_mc->thePlayer2, m_mc->theWorld);
    else
        m_states[1].reset();
}

void ModernCombatMod::onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick)
{
    (void)gui;
    (void)screenWidth;
    (void)screenHeight;
    (void)partialTick;

    if (!m_enabled || m_mc == nullptr || m_mc->fontRenderer == nullptr || m_mc->currentScreen != nullptr)
        return;

    if (m_states[0].wasGliding)
        m_mc->fontRenderer->drawStringWithShadow("\xc2\xa7" "aP1 Elytra: Gliding", 4, 4, 0xFFFFFF);
    else if (m_states[0].hudBannerTicks > 0 && m_states[0].hudBannerText != nullptr)
        m_mc->fontRenderer->drawStringWithShadow(m_states[0].hudBannerText, 4, 4, 0xFFFFFF);

    if (m_mc->isSplitScreenActive() && m_mc->thePlayer2 != nullptr)
    {
        const int y2 = (screenHeight / 2) + 4;
        if (m_states[1].wasGliding)
            m_mc->fontRenderer->drawStringWithShadow("\xc2\xa7" "aP2 Elytra: Gliding", 4, y2, 0xFFFFFF);
        else if (m_states[1].hudBannerTicks > 0 && m_states[1].hudBannerText != nullptr)
            m_mc->fontRenderer->drawStringWithShadow(m_states[1].hudBannerText, 4, y2, 0xFFFFFF);
    }
}
