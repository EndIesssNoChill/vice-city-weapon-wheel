// Vice City (PS2, SLUS-20552) weapon wheel for a libretro/pcsx2 frontend.
// Excerpt from the Davy Jones frontend: Direct2D drawing + input logic.
// Host hooks it needs: g_d2d (ID2D1DeviceContext), Font(), g_menuLock, g_buttons/g_axes/g_pressure,
// MemRead/MemWrite (PS2 EE RAM). Call WeaponWheel(ped, inCar) once per input poll and
// DrawWeaponWheel(x, y, w, h) after drawing the game frame.

// ---------------------------------------------------------------- weapon wheel (Vice City)
// Hold LB: a ring of the game's own weapon tiles (Assets\Weapons, pulled from GTA3.IMG on the disc),
// one per filled slot. RS picks, releasing LB equips. Input side lives in ApplyControlProfile.
struct WheelSlot { int slot, type, clip, total; };
static bool g_wheelOpen = false;
static int g_wheelSel = -1;                 // index into g_wheelSlots
static std::vector<WheelSlot> g_wheelSlots;
static std::vector<ComPtr<ID2D1Bitmap>> g_weaponIcons;   // by weapon type
static bool g_weaponIconsTried = false;

static const wchar_t* const kWeaponIcon[] = {
    L"fist", L"brassknuckle", L"screwdriver", L"golfclub", L"nitestick", L"knifecur", L"bat", L"hammer",
    L"cleaver", L"machete", L"katana", L"chnsaw", L"grenade", L"grenade", L"teargas", L"molotov",
    L"", L"colt45", L"python", L"chromegun", L"shotgspa", L"buddyshot", L"tec9", L"uzi",
    L"ingramsl", L"mp5lng", L"m4", L"ruger", L"sniper", L"laser", L"rocketla", L"flame",
    L"m60", L"minigun", L"bomb", L"", L"camera" };
static const wchar_t* const kWeaponName[] = {
    L"Fist", L"Brass Knuckles", L"Screwdriver", L"Golf Club", L"Nightstick", L"Knife", L"Baseball Bat", L"Hammer",
    L"Meat Cleaver", L"Machete", L"Katana", L"Chainsaw", L"Grenades", L"Remote Grenades", L"Tear Gas", L"Molotovs",
    L"Rocket", L"Pistol", L"Python", L"Shotgun", L"Spaz Shotgun", L"Stubby Shotgun", L"Tec-9", L"Uzi",
    L"Ingram", L"MP5", L"M4", L"Ruger", L"Sniper Rifle", L"Laser Sniper", L"Rocket Launcher", L"Flamethrower",
    L"M60", L"Minigun", L"Detonator", L"Heli Cannon", L"Camera" };
static const int kWeaponTypes = (int)(sizeof(kWeaponIcon) / sizeof(kWeaponIcon[0]));

static void LoadWeaponIcons()
{
    g_weaponIconsTried = true;
    g_weaponIcons.assign(kWeaponTypes, nullptr);
    wchar_t path[MAX_PATH];
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&LoadWeaponIcons), &self);
    GetModuleFileNameW(self, path, MAX_PATH);
    std::wstring dir = path;
    dir = dir.substr(0, dir.find_last_of(L'\\') + 1) + L"Assets\\Weapons\\";
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return;
    for (int t = 0; t < kWeaponTypes; t++)
    {
        if (!kWeaponIcon[t][0]) continue;
        ComPtr<IWICBitmapDecoder> dec; ComPtr<IWICBitmapFrameDecode> frame; ComPtr<IWICFormatConverter> conv;
        std::wstring file = dir + kWeaponIcon[t] + L".png";
        if (FAILED(wic->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec))) continue;
        if (FAILED(dec->GetFrame(0, &frame)) || FAILED(wic->CreateFormatConverter(&conv))) continue;
        if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeMedianCut))) continue;
        g_d2d->CreateBitmapFromWicBitmap(conv.Get(), nullptr, &g_weaponIcons[t]);
    }
}

static void DrawText(const std::wstring& s, IDWriteTextFormat* f, D2D1_RECT_F r, ID2D1Brush* b);

static void DrawWeaponWheel(float gx, float gy, float gw, float gh)
{
    std::lock_guard<std::mutex> lock(g_menuLock);
    if (!g_wheelOpen || g_wheelSlots.empty()) return;
    if (!g_weaponIconsTried) LoadWeaponIcons();

    const float u = gh / 1080.0f;
    const float cx = gx + gw / 2, cy = gy + gh / 2;
    const float radius = 300 * u, tile = 132 * u;
    ComPtr<ID2D1SolidColorBrush> shade, ring, white, glow, muted;
    g_d2d->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.55f), &shade);
    g_d2d->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.18f), &ring);
    g_d2d->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
    g_d2d->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.35f), &glow);
    g_d2d->CreateSolidColorBrush(D2D1::ColorF(0.75f, 0.75f, 0.8f, 1), &muted);

    g_d2d->FillRectangle(D2D1::RectF(gx, gy, gx + gw, gy + gh), shade.Get());
    g_d2d->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), ring.Get(), 2 * u);
    g_d2d->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius * 0.42f, radius * 0.42f), ring.Get(), 2 * u);

    const int n = (int)g_wheelSlots.size();
    for (int i = 0; i < n; i++)
    {
        const float a = -1.5707963f + i * 6.2831853f / n;   // first slot at the top, clockwise
        const float px = cx + cosf(a) * radius, py = cy + sinf(a) * radius;
        const bool sel = i == g_wheelSel;
        const float s = (sel ? tile * 1.25f : tile) / 2;
        const D2D1_RECT_F r = D2D1::RectF(px - s, py - s, px + s, py + s);
        if (sel)
        {
            g_d2d->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), s * 1.35f, s * 1.35f), glow.Get());
            g_d2d->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), s * 1.35f, s * 1.35f), white.Get(), 3 * u);
        }
        const int t = g_wheelSlots[i].type;
        if (t >= 0 && t < kWeaponTypes && g_weaponIcons.size() == (size_t)kWeaponTypes && g_weaponIcons[t])
            g_d2d->DrawBitmap(g_weaponIcons[t].Get(), &r, sel ? 1.0f : 0.8f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC, nullptr);
    }

    if (g_wheelSel >= 0 && g_wheelSel < n)
    {
        const WheelSlot& w = g_wheelSlots[g_wheelSel];
        const std::wstring name = w.type >= 0 && w.type < kWeaponTypes ? kWeaponName[w.type] : L"";
        DrawText(name, Font(34 * u, DWRITE_FONT_WEIGHT_BLACK, DWRITE_FONT_STYLE_ITALIC, DWRITE_TEXT_ALIGNMENT_CENTER),
                 D2D1::RectF(cx - 200 * u, cy - 40 * u, cx + 200 * u, cy + 4 * u), white.Get());
        if (w.slot >= 2)
        {
            wchar_t ammo[48];
            if (w.slot == 2 || w.slot == 9) swprintf_s(ammo, L"%d", w.total);
            else swprintf_s(ammo, L"%d-%d", w.total - w.clip > 0 ? w.total - w.clip : 0, w.clip);
            DrawText(ammo, Font(26 * u, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER),
                     D2D1::RectF(cx - 200 * u, cy + 6 * u, cx + 200 * u, cy + 44 * u), muted.Get());
        }
    }
}

// Weapon wheel input. Vice City ped: 10 weapon slots at +0x41C, 0x18 each
// (type, state, ammo in clip, ammo total, ...); current slot = signed byte at +0x518.
// A direct write to the slot byte is undone by the game, so equipping taps the game's own
// next-weapon (R2) until the slot matches: the game then loads the model and plays the swap.
static void WeaponWheel(uint32_t ped, bool inCar)
{
    auto bit = [](int id) { return (uint16_t)(1 << id); };
    const uint16_t lb = bit(RETRO_DEVICE_ID_JOYPAD_L), r2 = bit(RETRO_DEVICE_ID_JOYPAD_R2);
    static int held = 0, tapOut = 0, target = -1, presses = 0, phase = 0;
    static float savedSpeed = 1.f;
    const bool lbNow = (g_buttons & lb) != 0;
    g_buttons &= ~lb;

    auto close = [&](bool equip) {
        std::lock_guard<std::mutex> lock(g_menuLock);
        if (equip && g_wheelSel >= 0 && g_wheelSel < (int)g_wheelSlots.size())
        {
            target = g_wheelSlots[g_wheelSel].slot; presses = 0; phase = 0;
        }
        g_wheelOpen = false;
        MemWrite(0x004BAB60, 4, *(uint32_t*)&savedSpeed);
    };

    if (!ped || inCar)
    {
        if (g_wheelOpen) close(false);
        held = 0; target = -1;
        if (lbNow) g_buttons |= lb;   // in a car LB keeps its normal job
        return;
    }

    if (lbNow)
    {
        if (++held == 8)   // a short tap still reaches the game as L1
        {
            std::lock_guard<std::mutex> lock(g_menuLock);
            g_wheelSlots.clear();
            const int cur = (int8_t)MemRead(ped + 0x518, 1);
            for (int s = 0; s < 10; s++)
            {
                const uint32_t rec = ped + 0x41C + s * 0x18;
                const int type = (int)MemRead(rec, 4);
                const int total = (int)MemRead(rec + 12, 4);
                if (type < 0 || type >= kWeaponTypes || (s > 0 && type == 0)) continue;
                if (type == 16 || type == 35) continue;   // unfirable rocket, heli cannon
                if (s >= 2 && total <= 0) continue;
                g_wheelSlots.push_back({ s, type, (int)MemRead(rec + 8, 4), total });
                if (s == cur) g_wheelSel = (int)g_wheelSlots.size() - 1;
            }
            if (g_wheelSel >= (int)g_wheelSlots.size()) g_wheelSel = 0;
            g_wheelOpen = true;
            uint32_t sp = MemRead(0x004BAB60, 4);
            savedSpeed = *(float*)&sp;
            if (!(savedSpeed > 0.05f && savedSpeed < 10.f)) savedSpeed = 1.f;
        }
    }
    else
    {
        if (held > 0 && held < 8) tapOut = 4;
        if (g_wheelOpen) close(true);
        held = 0;
    }
    if (tapOut > 0) { tapOut--; g_buttons |= lb; }

    if (g_wheelOpen)
    {
        // RS picks the slot nearest the stick angle; RS never reaches the game or the camera.
        const float x = g_axes[2] / 32767.f, y = g_axes[3] / 32767.f;   // y down positive
        g_axes[2] = g_axes[3] = 0;
        float slow = 0.3f;
        MemWrite(0x004BAB60, 4, *(uint32_t*)&slow);
        std::lock_guard<std::mutex> lock(g_menuLock);
        const int n = (int)g_wheelSlots.size();
        if (n > 0 && x * x + y * y > 0.40f * 0.40f)
        {
            float a = atan2f(y, x) + 1.5707963f;   // 0 at the top, clockwise
            if (a < 0) a += 6.2831853f;
            g_wheelSel = (int)floorf(a / (6.2831853f / n) + 0.5f) % n;
        }
        g_buttons &= ~(bit(RETRO_DEVICE_ID_JOYPAD_A) | r2);   // no shooting or cycling while choosing
        return;
    }

    // Equip: tap R2 (next weapon) until the slot matches; give up after a full lap.
    if (target >= 0)
    {
        const int cur = (int8_t)MemRead(ped + 0x518, 1);
        if (cur == target || presses > 11) { target = -1; return; }
        if (phase < 3) { g_buttons |= r2; g_pressure[RETRO_DEVICE_ID_JOYPAD_R2] = 32767; }
        if (++phase >= 8) { phase = 0; presses++; }
    }
}

