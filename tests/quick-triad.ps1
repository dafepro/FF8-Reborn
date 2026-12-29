param(
    [Parameter(Mandatory=$true)][string]$GlewInclude,
    [string]$Zig='zig',
    [ValidateSet('windows','deck','both')][string]$Platform='both'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$include=(Resolve-Path -LiteralPath $GlewInclude).Path
$compiler=(Get-Command $Zig -CommandType Application).Source
$libs='-lopengl32','-lgdi32','-luser32','-lcomctl32','-lshell32','-lwinhttp','-ladvapi32'
$cases='update_ready','field_movement','field_pose','hd_locomotion','field_joint_pose','field_camera','field_scroll','field_motion','field_contact','field_stride','field_turn_pose','field_steering','field_dialogue','quick_rewards','quick_reward_settings','card_tracker','last_hand','quick_rematch',
       'field_followers','field_handoff','incident_save','incident_storage','incident_state','incident_frame','incident_menu',
       'world_train','world_frame_cost','world_edge_clip','world_textures','hd_regions','hd_context','hd_assemble','hd_stretch','hd_unpack','hd_field_io','deck_native_fields','field_fade','field_pages','field_menu_stability','scene_fit','opening_layout','battle_results_layout',
       'battle_parity','battle_pages','battle_pool','battle_wipe','battle_qol','card_transition','frame_rate_settings','controller_shortcuts','filter_panel_resize','motion_settings'
# Reborn uses a single settings mutex, so run the two suites sequentially.
foreach($target in 'windows','deck'){
    if($Platform -ne 'both' -and $Platform -ne $target){continue}
    $options=@('-DGEO_DIRECT_RENDERER')
    if($target -eq 'deck'){$options=@('-DGEO_STEAM_DECK','-march=znver2','-ffp-contract=off')}
    $folder=New-Item -ItemType Directory -Force -Path (Join-Path $root "dist/quick-tests/$target")
    Push-Location -LiteralPath $folder.FullName
    try{
        foreach($test in $cases){
            $source=Join-Path $PSScriptRoot "$test.cpp"
            Write-Output "Testing $test ($target)"
            # The receipt fixture is a test, not a Windows update installer.
            $exe=if($test -eq 'update_ready'){'fork_checks.exe'}else{"$test.exe"}
            & $compiler c++ -target x86-windows-gnu -std=c++17 -O2 -UNDEBUG -DGEO_NATIVE_CAPTURE -Wno-c23-extensions @options "-I$include" $source -o $exe @libs
            if($LASTEXITCODE){throw "$test build failed on $target"}
            & "./$exe"
            if($LASTEXITCODE){throw "$test failed on $target"}
        }
    }finally{Pop-Location}
}
