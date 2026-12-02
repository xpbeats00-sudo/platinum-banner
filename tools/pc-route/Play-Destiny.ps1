<#
.SYNOPSIS
  One-click PC launcher: starts the local stand-in servers and the original Destiny client in the
  D1 Reimagined shadPS4 fork with PC settings (keyboard and mouse, window size, audio pacing).
.DESCRIPTION
  Settings live in gamedata\destiny-pc.json (created with defaults on first run; edit and relaunch).
  Each launch:
    * refuses to start if the game or its servers are already running;
    * merges the display/network settings into the emulator's user\config.json (the emulator
      rewrites that file on exit, so it is only edited while the emulator is not running);
    * sets the fork's D1_* options for this session;
    * runs Start-D1Game.ps1 under a fresh run name, which keeps upstream's containment checks.
  In game: F10 opens the fork's video overlay (frame rate now, resolution for the next start);
  F8 reloads user\input_config\d1-pc.ini after you edit key bindings.
#>
param(
    # Print what would be applied and stop.
    [switch]$WhatIf,
    # Extra D1_KEY=VALUE settings for the stand-in servers (see Start-D1Game.ps1).
    [string[]]$ServerExtra = @(),
    # Extra or overriding D1_KEY=VALUE options for the game runtime, for this start only (for
    # measurements, e.g. D1_FPS=0 or D1_GPU_WAIT_YIELD=1). An empty value unsets the option.
    [string[]]$RuntimeExtra = @(),
    # Session name (default play-<time>).
    [string]$Name = '',
    # What the stand-in services serve:
    #   orbit           the geared level 40 Guardian at orbit with the Director open (default).
    #   guardian-rises  a new, unarmed Guardian who starts in A Guardian Rises, with the mission
    #                   driven by D1 Reimagined's step schedule (ps4/fixtures/56578/mission/
    #                   agr-steps-divide-waves.txt): objectives, the rifle, the Breach's Fallen on
    #                   their own triggers, the Divide, Dock 13 and the outro. No mission scripts.
    #   tower           straight into the Tower, by the story's own door: mission 1 served with
    #                   upstream's quick stand-in schedule (completed seconds after the spawn, waits
    #                   cut), the companion's post-game pushes, and an autopilot that presses Enter at
    #                   the title and holds CONTINUE (Start-TowerAutopilot.ps1). The Tower is served
    #                   as activity 165 with Tower North's 15 character groups (seen 2026-12-01: all
    #                   15 live, a civilian on arrival). The Guardian is mission 1's (level 2).
    #   tower-remap     the geared Guardian at orbit, with the social Tower served in place of the
    #                   Restoration mission: Set Destination > Earth > Restoration > Launch. Loads
    #                   and stays up, but no characters are placed on this route.
    [ValidateSet('orbit', 'guardian-rises', 'tower', 'tower-remap')][string]$Session = 'orbit',
    # tower: which extra areas' characters are placed (bundle tags of worlds/bundles.tsv):
    # 0x80c7a31a plaza and underwatch, 0x80c7a2ee hangar. 'none' = upstream's list (Tower North only).
    [string[]]$TowerBundles = @('0x80c7a31a', '0x80c7a2ee'),
    # tower: EXPERIMENTAL, crashes here. Serve the Tower's records with the server as authority (as
    # the mission sessions do), which is what places squads. On this route the game then crashed on
    # arrival in two of two runs (access violation at ...d3c0, sessions play-20261129-215814,
    # tower-b1), with upstream's list as well as the extended one. Without it the Tower loads and
    # stays up, with no characters.
    [switch]$TowerNpcs,
    # orbit and tower: the unlock-flag list served (empty = this script's default for the session).
    [string]$UnlockFlags = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$emuDir = Join-Path $root 'build\shadps4'
$settingsPath = Join-Path $root 'gamedata\destiny-pc.json'

$defaults = [ordered]@{
    windowWidth        = 1920
    windowHeight       = 1080
    # "Windowed", "Fullscreen" or "Fullscreen (Borderless)"
    fullscreenMode     = 'Windowed'
    # Keyboard and mouse layout (Destiny 2 style keys, mouse look, mouse in menus).
    pcKeyboardAndMouse = $true
    mouseLookSensitivity = ''      # empty = the fork's default
    mouseAimSensitivity  = ''      # while aiming; empty = default
    mouseInvertY       = $false
    # Menus: only the game's own circle cursor is shown; the Windows pointer is hidden over the game.
    hideSystemCursor   = $true
    menuCursorSpeed    = ''        # empty = the fork's default (1); unused when the cursor follows the pointer
    # The circle sits exactly where the mouse pointer is (Platinum Banner patch 0001). false = the
    # fork's original behaviour: the circle moves by the mouse's travel.
    menuCursorFollowsPointer = $true
    menuCursorSpace    = ''        # WxH of the game's cursor coordinates; empty = detect
    # Keyboard labels such as [Esc] in place of the controller button icons in the game's prompts
    # (Platinum Banner patch 0002). Labels: build\shadps4\user\input_config\d1-kbm-prompts.ini.
    # On by default again. It was switched off after the emulator crashed on entering the Divide in
    # mission 1 (session agr-1), seconds after a table was relabelled. Session agr-2 crashed at the
    # same place with this option off (access violation at 0x57ed3c0 in a game job thread, 4 s after
    # slice set 96), so the labels were not the cause of that crash.
    keyboardPrompts    = $true
    # Research aid: label every button icon with its code, e.g. [E005], to identify it.
    promptIconCodes    = $false
    # Target frame rate: 10..1000, 0 = uncapped, empty = the rate saved from the in-game F10
    # overlay (the console's 30 if none was saved). The game is 30 fps on a console; higher rates
    # use the fork's engine-clock patch. 120 is the owner's choice (2026-11-29). Measured here:
    # menus hold 110-120; in a cinematic the engine managed 45-94 updates a second and in the
    # Breach fights 28-58, and the fork's governor then lowers the target step by step (a visible
    # change of pace each time) and raises it again later. Change it in Destiny.exe > Settings.
    frameRate          = 120
    # The quicker frame-rate guard (Platinum Banner patch 0004). While the game's own code runs
    # fewer updates than the target, the game plays in slow motion. The fork's guard takes two or
    # more seconds per step down and minutes to climb back; this one lowers the rate to what the
    # PC holds within about half a second and tries higher again after 8 s.
    smoothFrameRate    = $true
    # The lowest rate the guard holds. Under it the game slows down instead of dropping frames.
    # The console's rate is 30; 20 keeps real time in the heaviest scenes measured here (21-28
    # updates a second in the Breach fights).
    minimumFrameRate   = 20
    # (With patch 0005 the frame-rate target is no longer lowered at all: this is only the point
    # under which the game slows down instead of taking longer time steps.)
    # Log only what the tools read (game state lines, input, errors), written in the background.
    # false = the emulator's full synchronous log (one graphics warning alone was logged 114,762
    # times in a short session).
    quietLog           = $true
    # The stand-in activity server prepares its lists with its native codec (D1_RSAT_NATIVE) instead
    # of running the game's own code for each one: 5 s instead of 150 s before a cinematic's
    # schedule was ready here, so an activity can be launched sooner after start-up.
    fastServerStart    = $true
    # Measurement: log the emulator's draw-path cost once a second (D1_DRAW_STATS).
    drawStats          = $false
    # The fork's rendering fixes that are off unless asked for: real occlusion queries, so glare
    # and lens flares stop at walls (D1_OCCLUSION), and stencil clears that keep to the game's
    # write mask, so the weapon sight's reticle draws (D1_STENCIL_CLEAR_MASK).
    renderFixes        = $true
    audioSync          = $true     # audio paced by the sound device (fewer drops and crackles)
    carryOnAfterStall  = $true     # do not let the game halt itself after a long stall
    showFps            = $false
    sessionMinutes     = 720
}
$settings = [ordered]@{}
foreach ($k in $defaults.Keys) { $settings[$k] = $defaults[$k] }
if (Test-Path -LiteralPath $settingsPath) {
    $saved = Get-Content -LiteralPath $settingsPath -Raw | ConvertFrom-Json
    foreach ($k in $defaults.Keys) { if ($null -ne $saved.$k) { $settings[$k] = $saved.$k } }
}
# Rewrite so new options appear in an existing file.
if (-not $WhatIf) {
    New-Item -ItemType Directory -Force (Split-Path $settingsPath) | Out-Null
    $settings | ConvertTo-Json | Set-Content -LiteralPath $settingsPath -Encoding utf8
}
if ($settings.fullscreenMode -notin 'Windowed', 'Fullscreen', 'Fullscreen (Borderless)') {
    throw "fullscreenMode must be Windowed, Fullscreen or Fullscreen (Borderless) (in $settingsPath)"
}

$running = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -in 'shadps4', 'd1-responder', 'shadnet-server', 'd1-activity-host' })
if ($running.Count -and -not $WhatIf) {
    throw "Already running: $(@($running | ForEach-Object { "$($_.ProcessName) ($($_.Id))" }) -join ', '). Close the game window first and wait a few seconds."
}

# -- emulator config ------------------------------------------------------------------------------
$configPath = Join-Path $emuDir 'user\config.json'
$config = if (Test-Path -LiteralPath $configPath) { Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json } else { [pscustomobject]@{} }
function Set-ConfigValue($obj, [string]$section, [string]$key, $value) {
    if (-not $obj.PSObject.Properties[$section]) { $obj | Add-Member -NotePropertyName $section -NotePropertyValue ([pscustomobject]@{}) }
    $s = $obj.$section
    if ($s.PSObject.Properties[$key]) { $s.$key = $value } else { $s | Add-Member -NotePropertyName $key -NotePropertyValue $value }
}
$fullscreen = $settings.fullscreenMode -ne 'Windowed'
$apply = @(
    @('GPU', 'window_width', [int]$settings.windowWidth), @('GPU', 'window_height', [int]$settings.windowHeight),
    @('GPU', 'full_screen', $fullscreen), @('GPU', 'full_screen_mode', [string]$settings.fullscreenMode),
    @('General', 'show_fps_counter', [bool]$settings.showFps),
    # 0 never hide, 1 hide when idle, 2 always hide (the fork's HideCursorState).
    @('Input', 'cursor_state', $(if ($settings.hideSystemCursor) { 2 } else { 1 })),
    # The local stand-in services only; nothing may leave this PC.
    @('General', 'shad_net_enabled', $true), @('General', 'shadnet_server', '127.0.0.1:31313'),
    @('General', 'shadnet_webapi_server', 'http://127.0.0.1:31315'), @('General', 'connected_to_network', $true),
    @('General', 'enable_upnp', $false), @('General', 'discord_rpc_enabled', $false),
    # Much shorter loads after the first run.
    @('Vulkan', 'pipeline_cache_enabled', $true),
    @('Vulkan', 'vkvalidation_core_enabled', $false),
    @('Log', 'sync', (-not [bool]$settings.quietLog)),
    # Background logging loses its last lines in a crash unless errors are flushed as they happen.
    @('Log', 'flush_level', 'error'),
    @('Log', 'filter', $(if ($settings.quietLog) {
        '*:error Tty:info Input:info Config:info Loader:info Core.Linker:info Core:warning Lib.VideoOut:info Render_Vulkan:critical Render:error Lib.NpParty:critical'
    } else { '' }))
)
foreach ($a in $apply) { Set-ConfigValue $config $a[0] $a[1] $a[2] }

# -- per-session options the fork reads from the environment ---------------------------------------
$sessionEnv = [ordered]@{
    D1_PC_LAYOUT         = $(if ($settings.pcKeyboardAndMouse) { '1' } else { '' })
    D1_MOUSE_LOOK_SENS   = [string]$settings.mouseLookSensitivity
    D1_MOUSE_ADS_SENS    = [string]$settings.mouseAimSensitivity
    D1_MOUSE_SENS        = [string]$settings.menuCursorSpeed
    D1_MOUSE_CURSOR_ABS  = $(if ($settings.menuCursorFollowsPointer) { '1' } else { '' })
    D1_MOUSE_CURSOR_SPACE = [string]$settings.menuCursorSpace
    D1_KBM_PROMPTS       = $(if ($settings.keyboardPrompts) { '1' } else { '' })
    D1_KBM_PROMPTS_DEBUG = $(if ($settings.promptIconCodes) { '1' } else { '' })
    D1_MOUSE_INVERT_Y    = $(if ($settings.mouseInvertY) { '1' } else { '' })
    D1_FPS               = [string]$settings.frameRate
    # 2 = the clock follows the engine (patch 0005); 1 = the quicker guard of patch 0004.
    D1_FPS_FAST_GUARD    = $(if ($settings.smoothFrameRate) { '2' } else { '' })
    D1_FPS_FLOOR         = $(if ($settings.smoothFrameRate) { [string]$settings.minimumFrameRate } else { '' })
    D1_DRAW_STATS        = $(if ($settings.drawStats) { '1' } else { '' })
    D1_OCCLUSION         = $(if ($settings.renderFixes) { '1' } else { '' })
    D1_STENCIL_CLEAR_MASK = $(if ($settings.renderFixes) { '1' } else { '' })
    D1_AUDIO_SYNC        = $(if ($settings.audioSync) { '1' } else { '' })
    D1_HITCH_HALT        = $(if ($settings.carryOnAfterStall) { '0' } else { '' })
}
foreach ($pair in @($RuntimeExtra | ForEach-Object { $_ -split ',(?=[A-Z0-9_]+=)' } | Where-Object { $_ })) {
    if ($pair -notmatch '^(D1_[A-Z0-9_]+)=(.*)$') { throw "RuntimeExtra must be D1_KEY=VALUE: $pair" }
    $sessionEnv[$Matches[1]] = $Matches[2]
}

if ($WhatIf) {
    "settings file: $settingsPath"
    $settings.GetEnumerator() | ForEach-Object { '  {0,-22} {1}' -f $_.Key, $_.Value }
    'emulator config changes:'
    $apply | ForEach-Object { '  {0}.{1} = {2}' -f $_[0], $_[1], $_[2] }
    'session options:'
    $sessionEnv.GetEnumerator() | ForEach-Object { '  {0,-20} {1}' -f $_.Key, $(if ($_.Value -eq '') { '(unset)' } else { $_.Value }) }
    return
}

$config | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $configPath -Encoding ascii
foreach ($k in $sessionEnv.Keys) {
    if ($sessionEnv[$k] -eq '') { Remove-Item -Path "env:$k" -ErrorAction SilentlyContinue } else { Set-Item -Path "env:$k" -Value $sessionEnv[$k] }
}

$name = if ($Name) { $Name } else { 'play-' + (Get-Date).ToString('yyyyMMdd-HHmmss') }
# Passed through `pwsh -File`, a list arrives as one comma-joined string; split it at KEY= starts.
$ServerExtra = @($ServerExtra | ForEach-Object { $_ -split ',(?=[A-Z0-9_]+=)' } | Where-Object { $_ })
if ($settings.fastServerStart -and -not ($ServerExtra -match '^D1_RSAT_NATIVE=')) { $ServerExtra = @('D1_RSAT_NATIVE=1') + $ServerExtra }

$sessionArgs = @{}
if ($UnlockFlags -and $Session -notin 'guardian-rises', 'tower') { $sessionArgs.UnlockFlags = $UnlockFlags }
if ($Session -notin 'guardian-rises', 'tower') {
    # The geared Guardian's profile with the new-character completion flags set: with upstream's
    # own file the character screen never draws the Guardian and the weapon slots are padlocked
    # (New-GearedProfile.ps1). Built once; upstream's profile is used when it cannot be built.
    $gearedProfile = Join-Path $root 'gamedata\d1r-staging\profile\profile-geared-unlocked.bin'
    if (-not (Test-Path -LiteralPath $gearedProfile)) {
        try { & (Join-Path $PSScriptRoot 'New-GearedProfile.ps1') | Write-Host }
        catch { Write-Host "The geared profile could not be built ($($_.Exception.Message)); using upstream's." -ForegroundColor Yellow }
    }
    if (Test-Path -LiteralPath $gearedProfile) { $sessionArgs.Profile = $gearedProfile }
}
if ($Session -eq 'tower-remap') {
    $fx = Join-Path $root 'third_party\d1reimagined-source\ps4\fixtures\56578'
    $stage = Join-Path $root 'gamedata\d1r-staging'
    # A staged copy of the lists with the extended Tower list beside them, and a world table whose
    # Tower rows name it. Upstream's files are not modified.
    $towerStage = Join-Path $stage 'mission-tower'
    New-Item -ItemType Directory -Force (Join-Path $stage 'sensor-cache') | Out-Null
    if (Test-Path -LiteralPath $towerStage) { Remove-Item -LiteralPath $towerStage -Recurse -Force }
    Copy-Item -LiteralPath (Join-Path $fx 'mission') -Destination $towerStage -Recurse
    & (Join-Path $PSScriptRoot 'New-TowerNpcList.ps1') -Fixtures $fx -OutFile (Join-Path $towerStage 'sensor-clients-city_tower_all-areas.txt') -Bundles @($(if ($TowerNpcs) { $TowerBundles } else { @() }) | ForEach-Object { $_ -split ',' } | Where-Object { $_ -and $_ -ne 'none' }) | Write-Host
    $tablePath = Join-Path $towerStage 'world-table-tower.txt'
    $tableText = [IO.File]::ReadAllText($tablePath)
    $handList = 'sensor-clients-city_tower_default1-squads.txt'
    if (-not $tableText.Contains($handList)) { throw "The Tower rows were not found in $tablePath (upstream's table changed?)" }
    [IO.File]::WriteAllText($tablePath, $tableText.Replace($handList, 'sensor-clients-city_tower_all-areas.txt'))
    $V = Join-Path $fx 'vendor'
    $ServerExtra = @(
        'D1_AH_ACTIVITY_REMAP=166:0',
        "D1_AH_WORLD_TABLE=$tablePath",
        'D1_INACTIVITY_MS=86400000',
        "D1_ACCOUNT_FILE=$V\account-currencies.bin",
        "D1_VENDOR_SALES=$V\vendor-sales.tsv",
        "D1_VENDOR_PROFILE_OBJ=$V\vendor-profile.obj",
        "D1_VENDOR_ITEM_TEMPLATE=$V\vendor-item-template.obj",
        'D1_VENDOR_ACCOUNT_SLOTS=308:869:25000,309:873:500,310:4548:200'
    ) + $ServerExtra
    if ($TowerNpcs) {
        $ServerExtra = @(
            'D1_AH_SENSOR_AUTHORITY=3,1,0',
            'D1_AH_WORLD_PERIOD_MS=33.333333',
            'D1_AH_SENSE_SCHEMAS=1:0x80800357,2:0x808005D9,3:0x80800830,4:0x80800387,0xC:0x80802C30,0x18:0x8080048A,0x1C:0x808005C3,0x27:0x80802B18',
            "D1_AH_SENSOR_CACHE=$stage\sensor-cache"
        ) + $ServerExtra
    }
}
if ($Session -in 'guardian-rises', 'tower') {
    # The settings tools\ps4_setup\d1-agr-run.ps1 and lab\tower-route\ending-run.ps1 -Waves serve
    # (D1 Reimagined at 834bbbb), without their unattended pad driving: a person plays.
    $fx = Join-Path $root 'third_party\d1reimagined-source\ps4\fixtures\56578'
    $ch = Join-Path $fx 'characters'
    $stage = Join-Path $root 'gamedata\d1r-staging'
    New-Item -ItemType Directory -Force (Join-Path $stage 'sensor-cache') | Out-Null
    $sessionArgs.Profile = Join-Path $ch 'profile-tutorial-t.bin'
    $sessionArgs.UnlockFlags = '98,308,419,440,834,2668,3391,5021,5998,6029,433,2539,2549,3558,3587,3520,3527,3531,3533,3534,3535,3536,3544,3568,3594,3595,305,2669,2670,3389'
    # A staged copy of the schedule and its lists (upstream's submodule stays untouched) with one
    # change: the "lights" step. Upstream arms that trigger 35 s after the dark room is entered and
    # then waits up to 900 s for the player to walk into it. A person who is already past the spot
    # never reports it, so the mission stood still (session agr-1, 2026-11-29). Here the step goes
    # ahead by itself 25 s after it is armed.
    $missionStage = Join-Path $stage 'mission'
    if (Test-Path -LiteralPath $missionStage) { Remove-Item -LiteralPath $missionStage -Recurse -Force }
    Copy-Item -LiteralPath (Join-Path $fx 'mission') -Destination $missionStage -Recurse
    $steps = Join-Path $missionStage 'agr-steps-divide-waves.txt'
    $stepText = [IO.File]::ReadAllText($steps)
    # Further changes (2026-11-29, owner's report: "the Ghost's dialogue does not come through and
    # the lights and the Fallen wait; the gate's trigger needs work"). The Ghost's lines are not
    # served at all (they come from the mission's scripts, which this route does not have); the
    # schedule's fixed waits stand in for their length, so the player stood in the dark for up to
    # 82 s with nothing said (35 s + up to 25 s + 22 s). The waits are shortened, and the three
    # trigger steps from the Divide's gate to Dock 13, which waited four hours for the player to
    # touch one exact spot, go ahead by themselves after two minutes.
    # Each entry: the schedule's text, its replacement. Every one must be found exactly once.
    $edits = @(
        @('^0xfc0e45a3/0x1d/120|900', '^0xfc0e45a3/0x1d/120|6'),
        @("164  +35  0x4786c0e0  agr-b-light-armed.txt", "164  +10  0x4786c0e0  agr-b-light-armed.txt"),
        @("164  +22  0x4786c0e0  agr-b-lights.txt", "164  +8  0x4786c0e0  agr-b-lights.txt"),
        @('^0x992bb471/0x1d/39|14400', '^0x992bb471/0x1d/39|120'),
        @('^0x992bb471/0x1d/40|14400', '^0x992bb471/0x1d/40|120'),
        @('^0x992bb471/0x1d/41|14400', '^0x992bb471/0x1d/41|120')
    )
    foreach ($e in $edits) {
        $count = ([regex]::Matches($stepText, [regex]::Escape($e[0]))).Count
        if ($count -ne 1) { throw "Schedule step '$($e[0])' was found $count times in $steps (upstream's schedule changed?)" }
        $stepText = $stepText.Replace($e[0], $e[1])
    }
    [IO.File]::WriteAllText($steps, $stepText)
    if ($Session -eq 'tower') {
        # Upstream's quick stand-in (lab-agr-quick-then-reveal-steps.txt) without its reveal rows:
        # mission 1 completes by a step, the post-game follows, and CONTINUE launches 165, served
        # as the Tower (world-table-tower.txt). Its waits are cut: the 120 s stand-in for the intro
        # cinematic's incident (a black screen) to 5 s, and the 60 s and 30 s before the completion
        # and the post-game to 15 s and 10 s. Lab timing, not retail.
        $steps = Join-Path $missionStage 'quick-to-tower.txt'
        $quick = @(Get-Content -LiteralPath (Join-Path $missionStage 'lab-agr-quick-then-reveal-steps.txt') | Where-Object { $_ -notmatch '^165\s' }) -join "`n"
        foreach ($e in @(@('@2014|120 ', '@2014|5   '), @('+60       ', '+15       '), @('+30       ', '+10       '))) {
            $count = ([regex]::Matches($quick, [regex]::Escape($e[0]))).Count
            if ($count -ne 1) { throw "Quick schedule step '$($e[0])' was found $count times (upstream's schedule changed?)" }
            $quick = $quick.Replace($e[0], $e[1])
        }
        [IO.File]::WriteAllText($steps, $quick + "`n")
        $V = Join-Path $fx 'vendor'
        $ServerExtra = @(
            "D1_ACCOUNT_FILE=$V\account-currencies.bin",
            "D1_VENDOR_SALES=$V\vendor-sales.tsv",
            "D1_VENDOR_PROFILE_OBJ=$V\vendor-profile.obj",
            "D1_VENDOR_ITEM_TEMPLATE=$V\vendor-item-template.obj",
            'D1_VENDOR_ACCOUNT_SLOTS=308:869:25000,309:873:500,310:4548:200',
            "D1_ORACLE=$(Join-Path $root 'gamedata\d1r-workspace\d1-server\target\release\d1-oracle.exe')"
        ) + $ServerExtra
    }
    $ServerExtra = @(
        "D1_AH_MISSION_STEPS=$steps",
        'D1_AH_SENSOR_AUTHORITY=3,1,0',
        "D1_AH_CONTROL_FILE=$stage\ah-control.txt",
        "D1_INVENTORY=$ch\inventory-tutorial",
        "D1_ROSTER_DIR=$ch\rosters-f0-tutorial",
        "D1_LOOT_GRANT=0x827dbaf0=0xd100000000000401:$ch\grants\khvostov-3598.bin|$ch\grants\profile-tutorial-th.bin",
        "D1_LOOT_GRANT_ROSTER=$ch\roster-def1200-helm-saint14",
        'D1_AH_WORLD_PERIOD_MS=33.333333',
        'D1_AH_SENSE_SCHEMAS=1:0x80800357,2:0x808005D9,3:0x80800830,4:0x80800387,0xC:0x80802C30,0x18:0x8080048A,0x1C:0x808005C3,0x27:0x80802B18',
        "D1_PROFILE_PUSH_FILE=$stage\profile-push.bin",
        "D1_AH_WORLD_TABLE=$fx\mission\world-table-tower.txt",
        'D1_INACTIVITY_MS=86400000',
        "D1_AH_SENSOR_CACHE=$stage\sensor-cache"
    ) + $ServerExtra
    foreach ($f in 'profile-push.bin', 'profile-push.item', 'profile-push.soid') {
        Remove-Item -LiteralPath (Join-Path $stage $f) -Force -ErrorAction SilentlyContinue
    }
    Remove-Item -LiteralPath (Join-Path $stage 'ah-control.txt') -Force -ErrorAction SilentlyContinue
    # The end of the mission: XP, completion, the ship, the scoreboard and the post-game screens are
    # pushed by a background companion at the moments upstream's unattended route pushes them.
    $shell = (Get-Process -Id $PID).Path
    Start-Process -FilePath $shell -WindowStyle Hidden -ArgumentList @(
        '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$(Join-Path $PSScriptRoot 'Watch-GuardianRises.ps1')`"",
        '-Name', $name, '-Fixtures', "`"$fx`"", '-Staging', "`"$stage`"",
        '-BootRoot', "`"$(Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot')`""
    ) | Out-Null
    if ($Session -eq 'tower') {
        Start-Process -FilePath $shell -WindowStyle Hidden -ArgumentList @(
            '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$(Join-Path $PSScriptRoot 'Start-TowerAutopilot.ps1')`"", '-Name', $name
        ) | Out-Null
        Write-Host 'Going straight to the Tower: hands off the keyboard and mouse until you are there (about two minutes).' -ForegroundColor Yellow
    }
}
Write-Host "Starting the local servers and Destiny (session $name)..." -ForegroundColor Cyan
Write-Host 'The game window opens in about half a minute. Close it to end the session.'
Write-Host 'F10: frame rate and resolution.  F8: reload key bindings.  Settings: gamedata\destiny-pc.json'
& (Join-Path $PSScriptRoot 'Start-D1Game.ps1') -Name $name -Minutes ([int]$settings.sessionMinutes) -ServerExtra $ServerExtra @sessionArgs
Write-Host 'Session ended; servers stopped.' -ForegroundColor Cyan
