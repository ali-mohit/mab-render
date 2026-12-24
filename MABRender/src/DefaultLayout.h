#pragma once

// Window layout for the first run. ImGui writes the user's own layout to imgui.ini afterwards.
static const char* s_DefaultLayout = R"([Window][DockSpace Demo]
Pos=0,0
Size=1600,900
Collapsed=0

[Window][Viewport]
Pos=0,26
Size=1169,874
Collapsed=0
DockId=0x00000001,0

[Window][Scene]
Pos=1171,26
Size=429,640
Collapsed=0
DockId=0x00000005,0

[Window][Settings]
Pos=1171,668
Size=429,232
Collapsed=0
DockId=0x00000006,0

[Docking][Data]
DockSpace     ID=0xF2944C7F Window=0x4647B76E Pos=0,26 Size=1600,874 Split=X
  DockNode    ID=0x00000001 Parent=0xF2944C7F SizeRef=1169,874 CentralNode=1 HiddenTabBar=1
  DockNode    ID=0x00000004 Parent=0xF2944C7F SizeRef=429,874 Split=Y
    DockNode  ID=0x00000005 Parent=0x00000004 SizeRef=429,640 HiddenTabBar=1
    DockNode  ID=0x00000006 Parent=0x00000004 SizeRef=429,232 HiddenTabBar=1
)";
