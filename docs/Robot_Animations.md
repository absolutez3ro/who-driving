# Robot seat animations

Open `/Game/Assets/Characters/Robot/DA_GRobotAnimations` in the Content Browser. The Vehicle Combat component on `BP_GFirstPersonCharacter` holds the reference under Combat → Animation → Robot Animations.

## Replace a clip

1. Import an animation for `SKM_Robot_Skeleton` in the Robot/Animations folder. Keep the root fixed and animate the pelvis relative to the starting seat. Use the same axes and centimetre scale as the existing clips.
2. In **Seats**, select the starting seat. **Driver** is front left. **Front Passenger** is front right.
3. Set **Transfers** for the destination. Each direction has its own clip. For example, Driver → Rear Right uses `A_SeatFrontLeftToRearRight`. The first and last frames should match the two seats' resting poses.
4. Set **Window** for each seat. Its first frame defines the seated idle and its final frame faces forward with the torso upright. The replicated window alpha samples this clip in either direction. The upper body turns with aim after deployment. Keep the end of the spring weighted to `waist_tip` and the rotating torso to `spine_03`.
5. Save the data asset. No C++ rebuild or graph changes are needed for a replacement clip.

**Pose Offset** translates the pose in mesh space in centimetres. The seating component's Transition Duration and each seat's Window Duration control playback independently of asset length.

## Runtime

The hidden character meshes supply movement and weapon poses. The world robot runs `UGRobotAnimInstance`, reads seat reservations against server time and fits travel to the seat anchors. Weapon IK fades out during transfers so the clip controls the hands, then returns on arrival.

## First-person view

`GothFirstPerson` uses **First Person Body** from the same data asset at runtime. `SKM_RobotFirstPerson` omits the head and neck and shares the world robot's skeleton, pose and grip sockets. Keep both Blueprint mesh components in place. The owner sees the body and limbs, and other players see the complete robot.

After bone evaluation the camera follows `head` with **Eye Offset** in centimetres relative to horizontal look direction. **Chest Clearance** sets the desired height above `spine_03`. Extra lift is limited to 8 cm and fades as the head moves sideways past the chest. During transfers **Transfer Look Weight** controls the pitch and yaw contribution from `fp_camera`. Set it to zero for manual look only. The camera follows the head through the window animation and the subsequent aim turn.

## Verify the setup

Run the following from the repository root in PowerShell with the UE 5.8 editor binaries on PATH.

```powershell
UnrealEditor-Cmd.exe "$PWD/Whos_Driving/Whos_Driving.uproject" -run=pythonscript "-script=$PWD/Whos_Driving/Tools/Verify_Robot_Animations.py" -unattended -nop4 -nullrhi -nosound
```

The test spawns transient actors and samples all 12 transfers, four window poses and a full turn at each window. It checks pose agreement between the two meshes, camera clearance, transfer tilt and return to manual look. It compares end positions against the resting pelvis at the destination with a 1 cm tolerance. For multiplayer QA, use a listen server and another player to check cancellation, delayed replication, weapon grip and camera clearance while driving.
