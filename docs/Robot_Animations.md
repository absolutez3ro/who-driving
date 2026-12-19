# Robot seat animations

Open `/Game/Assets/Characters/Robot/DA_GRobotAnimations` in the Content Browser. The Vehicle Combat component on `BP_GFirstPersonCharacter` holds the reference under Combat → Animation → Robot Animations.

## Replace a clip

1. Import an animation for `SKM_Robot_Skeleton` in the Robot/Animations folder. Keep the root fixed and animate the pelvis relative to the starting seat. Use the same axes and centimetre scale as the existing clips.
2. In **Seats**, select the starting seat. **Driver** is front left. **Front Passenger** is front right.
3. Set **Transfers** for the destination. Each direction has its own clip. For example, Driver → Rear Right uses `A_SeatFrontLeftToRearRight`. The first and last frames should match the two seats' resting poses.
4. Set **Window** for each seat. Its first frame defines the seated idle and its final frame faces forward with the torso upright. The replicated window alpha samples this clip in either direction. The upper body turns with aim after deployment. Keep the end of the spring weighted to `waist_tip` and the rotating torso to `spine_03`.
5. Save the data asset. No C++ rebuild or graph changes are needed for a replacement clip.

**Pose Offset** translates the pose in mesh space in centimetres. **Window Camera Adjustment** adds to the seat's window offset in character space. Positive lateral travel is mirrored on the left. The seating component's Transition Duration and each seat's Window Duration control playback independently of asset length.

## Runtime

The existing hidden character meshes supply movement and weapon poses. The two visible meshes use `UGRobotAnimInstance`. The world mesh reads seat reservations against server time and adjusts horizontal travel to the actual seat anchors. Vertical motion comes from the clip. The arms mesh follows the first-person driver. Keep the existing Blueprint component identifiers when replacing meshes so existing references survive.

## Verify the setup

Run the following from the repository root in PowerShell with the UE 5.8 editor binaries on PATH.

```powershell
UnrealEditor-Cmd.exe "$PWD/Whos_Driving/Whos_Driving.uproject" -run=pythonscript "-script=$PWD/Whos_Driving/Tools/Verify_Robot_Animations.py" -unattended -nop4 -nullrhi -nosound
```

The test spawns transient actors and samples all 12 transfers, four window poses and a full turn at each window. It compares end positions against the resting pelvis at the destination with a 1 cm tolerance. For multiplayer QA, use a listen server and another player to check cancellation, delayed replication, weapon grip and camera clearance while driving.
