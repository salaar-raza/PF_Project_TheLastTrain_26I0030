#include "..\..\include\simulator.h"
#include "..\..\include\physics.h"
#include "..\..\include\switches.h"
#include "..\..\include\logger.h"
#include "..\..\include\level.h"
#include "..\..\include\viewer_iface.h"
#include "..\..\include\util.h"
#include<thread>
#include<chrono>
#include<iostream>
#include<string>
#include<fstream>
#include<cmath>
#include<algorithm>

using namespace std;

// Modular simulation loop using primitive variables
bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES])
{
    if(energy<=0 || time<=0)
    {
        return true;
    }

    int objectiveCount=0;
    
    for(int i=0; i<NUM_OBJECTIVES; i++)
    {
        if(objectives[i]==true)
            objectiveCount++;
    }

    if(objectiveCount==NUM_OBJECTIVES)
        return true;

    return false;
}
bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount)
{
    if(!(currentFloor==5 && currentRoom==1))
        return false;

    if(objectives[OBJ_CABINET_UNLOCKED])
        return false;


    if(code==nullptr || (code[0]!='4' || code[1]!='2' || code[2]!='7' || code[3]!='\0'))
        return false;
    else
    {
        for(int i=0; i<entityCount; i++)
        {
            if(roomEntities[currentFloor-1][currentRoom-1][i]=='^')
            {
                objectives[OBJ_CABINET_UNLOCKED]=true;
                score+=SCORE_CABINET_UNLOCK;
                return true;
                
            }
        }
    }
    return false;
}
bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES])
{
    if(itemSymbol==ENT_MASTER_KEY)
    {
        if(unlockFloor3Door(inventory, inventoryCount))
        {
            if(currentFloor==3 && (currentRoom==1 || currentRoom==2))
            {
                applyResourceDelta(energy, time,COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
                return true;
            }
        }
    }
    else if(itemSymbol==ENT_FUSE)
    {
        if(currentFloor==3 && currentRoom==4)
        {
            if(installFuseControlPanel(inventory, inventoryCount,objectives, score))
            {
                applyResourceDelta(energy, time,COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
                return true;
            }
        }
    }
    return false;
}

bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score)
{
    if(objectives[OBJ_CLUE_4] && objectives[OBJ_CLUE_2] && objectives[OBJ_CLUE_7])
        return false;

    for(int i=0; i<entityCount; i++)
    {
        if(roomEntities[currentFloor-1][currentRoom-1][i]==ENT_CLUE_2 && !(objectives[OBJ_CLUE_2]))
        {
            objectives[OBJ_CLUE_2]=true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
        }
        else if(roomEntities[currentFloor-1][currentRoom-1][i]==ENT_CLUE_4 && !(objectives[OBJ_CLUE_4]))
        {
            objectives[OBJ_CLUE_4]=true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
        }
        else if(roomEntities[currentFloor-1][currentRoom-1][i]==ENT_CLUE_7 && !(objectives[OBJ_CLUE_7]))
        {
            objectives[OBJ_CLUE_7]=true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
        }
    }

    applyResourceDelta(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);
    return true;
}
bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES])
{
    int itemFound=-1;
    for(int i=0; i<entityCount; i++)
    {
        if(roomEntities[currentFloor-1][currentRoom-1][i]==itemSymbol)
        {
            itemFound=i;
            break;
        }
    }
    if(itemFound==-1)
        return false;

    if(hasItem(inventory, inventoryCount, itemSymbol))
        return false;

    if (itemSymbol == ENT_CLUE_2 || itemSymbol == ENT_CLUE_4 || itemSymbol == ENT_CLUE_7 || itemSymbol==ENT_PASSENGER || itemSymbol==ENT_CONTROL_PANEL)
        return false;
    
    if(itemSymbol!=ENT_ENERGY_PACK && itemSymbol!=ENT_EMERGENCY_TOOLKIT && itemSymbol!=ENT_OBSERVATION_TOKEN)
    {
        if(itemSymbol==ENT_MASTER_KEY)
        {
            objectives[OBJ_MASTER_KEY]=true;
            applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        }
        else if(itemSymbol==ENT_CABINET_TRAIN_KEY)
        {
            if(objectives[OBJ_CABINET_UNLOCKED])
            {
                objectives[OBJ_TRAIN_KEY]=true;
                applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
                applyScoreDelta(score, SCORE_TRAIN_KEY);
            }
            else
                return false;
        }
        else if(itemSymbol==ENT_FUSE)
        {
            objectives[OBJ_FUSE_COLLECTED]=true;
            applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        }
        else if(itemSymbol==ENT_MEDICAL_KIT)
        {
            applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        }
        else if(itemSymbol==ENT_LIFT_PASS)
        {
            objectives[OBJ_LIFT_PASS]=true;
            applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
            applyScoreDelta(score, SCORE_LIFT_PASS);
        }
        else if(itemSymbol==ENT_EMERGENCY_CARD)
        {
            applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        }
        else if(itemSymbol==ENT_CAT_CARRIER)
        {
            objectives[OBJ_CAT_CARRIER]=true;
            applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        }
        if(itemSymbol==ENT_CAT)
        {
            if(objectives[OBJ_CAT_CARRIER])
                {
                    applyResourceDelta(energy,time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
                    applyScoreDelta(score, SCORE_SECURE_CAT);
                    objectives[OBJ_CAT_SECURED]=true;
                }
            else
                return false;
        }
        else
        {
            if(inventoryCount>=MAX_INVENTORY_CAPACITY)
                return false;
            
            inventory[inventoryCount]=itemSymbol;
            inventoryCount++;
        }
        for(int i=0; i<entityCount; i++)
        {
            if(roomEntities[currentFloor-1][currentRoom-1][i]==itemSymbol)
            {
                roomEntities[currentFloor-1][currentRoom-1][i]=ENT_NONE;

                for(int j=i; j<entityCount-1; j++)
                    roomEntities[currentFloor-1][currentRoom-1][j]=roomEntities[currentFloor-1][currentRoom-1][j+1];

                entityCount--;
                roomEntities[currentFloor-1][currentRoom-1][entityCount]=ENT_NONE;
                break;
            }
        }
        return true;
    }
    else
    {
        if(itemSymbol==ENT_ENERGY_PACK)
        {
            applyResourceDelta(energy, time, BONUS_ENERGY_PACK, 0);
        }
        else if(itemSymbol==ENT_EMERGENCY_TOOLKIT)
        {
            applyResourceDelta(energy, time, BONUS_EMERGENCY_TOOLKIT, 0);
        }
        else if(itemSymbol==ENT_OBSERVATION_TOKEN)
        {
            applyResourceDelta(energy, time, 0, BONUS_OBSERVATION_TOKEN);
        }
        for(int i=0; i<entityCount; i++)
        {
            if(roomEntities[currentFloor-1][currentRoom-1][i]==itemSymbol)
            {
                roomEntities[currentFloor-1][currentRoom-1][i]=ENT_NONE;

                for(int j=i; j<entityCount-1; j++)
                    roomEntities[currentFloor-1][currentRoom-1][j]=roomEntities[currentFloor-1][currentRoom-1][j+1];

                entityCount--;
                roomEntities[currentFloor-1][currentRoom-1][entityCount]=ENT_NONE;
                break;
            }
        }
        return true;
    }
    return false;
}
bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational)
{
    char connType='#';
    if(!(isDirectlyConnected(currentFloor, currentRoom, targetFloor, targetRoom, horizontalConn, connType)))
        return false;

    if(!(canTraverse(targetFloor, targetRoom, connType, inventory, inventoryCount, emergencyTripsLeft, lift2Operational)))
        return false;

    if(connType==CONN_DOOR || connType==CONN_LOCKED_DOOR || connType=='S')
    {
        applyResourceDelta(energy, time, COST_MOVE_ORDINARY_ENERGY, COST_MOVE_ORDINARY_TIME);
    }
    else if(connType==CONN_WINDOW)
    {
        applyResourceDelta(energy, time, COST_MOVE_WINDOW_ENERGY, COST_MOVE_WINDOW_TIME);
    }
    else if(connType=='V')
    {
        applyResourceDelta(energy, time, COST_MOVE_LIFT_ENERGY, COST_MOVE_LIFT_TIME);
    }
    else if(connType=='X')
    {
        if(lift2Operational && hasItem(inventory, inventoryCount, ENT_LIFT_PASS))
        {
            applyResourceDelta(energy, time, COST_MOVE_LIFT_ENERGY, COST_MOVE_LIFT_TIME);
        }
        else if(hasItem(inventory, inventoryCount, ENT_EMERGENCY_CARD) && emergencyTripsLeft>0)
        {
            applyResourceDelta(energy, time, COST_MOVE_LIFT_ENERGY, COST_MOVE_LIFT_TIME);
            emergencyTripsLeft--;
        }
        else
            return false;
    }
    currentFloor=targetFloor;
    currentRoom=targetRoom;
    return true;

}
//Making some helper functions before runSimulation()
void commandListPrint()
{
    cout<<"To move: {target floor}{target room}"<<endl;
    cout<<"To collect an item: type 'collect'"<<endl;
    cout<<"To remove an item from inventory: type 'remove'"<<endl;
    cout<<"To inspect the room: type 'inspect'"<<endl;
    cout<<"To interact: type 'interact'"<<endl;
    cout<<"To exit the game: type 'exit'"<<endl;
    cout<<"To save the game: type 'save'"<<endl;
    cout<<"To escape through the train: type 'escape'"<<endl;
}

bool hasSaveFile(const char* filename)
{
    ifstream savefile(filename);
    if(savefile.good())
        return true;
    return false;
}

int countObjectives(const bool objectives[NUM_OBJECTIVES])
{
    int objectiveCount=0;
    for(int i=0; i<NUM_OBJECTIVES; i++)
    {
        if(objectives[i]==true)
            objectiveCount++;
    }
    return objectiveCount;
}
void getErrorMessage(int playerFloor,int playerRoom,int targetFloor,int targetRoom,const bool objectives[NUM_OBJECTIVES],int objectiveCount,const char inventory[MAX_INVENTORY_CAPACITY],int inventoryCount,const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR-1],int emergencyTripsLeft,string& statusMessage)
{
    statusMessage="";
    if(playerFloor==targetFloor)
    {
        if(playerRoom!=targetRoom)
        {
            if(abs(playerRoom-targetRoom)==1)
            {
                if((horizontalConn[playerFloor-1][min(playerRoom, targetRoom)-1]=='L') && (unlockFloor3Door(inventory, inventoryCount)==false))
                {
                    statusMessage= "You are trying to move through a locked door!\nHint: Locked door requires a master key";
                    return;
                }
                if(horizontalConn[playerFloor-1][min(playerRoom, targetRoom)-1]=='#')
                {
                    statusMessage= "You can not move through a solid wall";
                    return;
                }
            }
            else
            {
                statusMessage="You can only move to the adjacent rooms";
                return;
            }
        }
        else
        {
            statusMessage="You remained in the same room";
            return;
        }
        return;
    }
    else
    {
        //copying into shorter variables just for some cleanliness
        int pF=playerFloor,
            pR=playerRoom,
            tF=targetFloor,
            tR=targetRoom;
        
        if ((pF == 1 || pF == 2) && (pR == 2 || pR == 3))
        {
            if ((tF != 1 && tF != 2) || (tR != 2 && tR != 3))
            {
                statusMessage = "You can only move between floors 1 & 2 using lift 1";
            }
            return;
        }
        if(pR==tR)
        {
            if((pF==1 && pR==1) && (tF!=2))
            {
                statusMessage="You can not move more than one floor using a staircase";
                return;
            }
            else if((pF==2 && pR==1) && (tF!=3 && tF!=1))
            {
                statusMessage="You can not move more than one floor using a staircase";
                return;
            }
            else if((pF==3 && pR==1) && (tF!=2))
            {
                statusMessage="You can not move more than one floor using a staircase";
                return;
            }
            else if((pF==4 && pR==1) && (tF!=5))
            {
                statusMessage="You can not move more than one floor using a staircase";
                return;
            }
            else if((pF==5 && pR==1) && (tF!=4))
            {
                statusMessage="You can not move more than one floor using a staircase";
                return;
            }
            else if((pF==2 && pR==4) && (tF!=4 && tF!=5))
            {
                statusMessage="Lift 2 runs between only floors 2,4 and 5";
                return;
            }
            else if((pF==4 && pR==4) && (tF!=2 && tF!=5))
            {
                statusMessage="Lift 2 runs between only floors 2,4 and 5";
                return;
            }
            else if((pF==5 && pR==4) && (tF!=2 && tF!=4))
            {
                statusMessage="Lift 2 runs between only floors 2,4 and 5";
                return;
            }
            else if((pF==2 || pF==4 || pF==5) && (pR==4) && (tF==2 || tF==4 || tF==5) && (objectives[OBJ_FUSE_INSTALLED]==false) && (hasItem(inventory, inventoryCount, ENT_EMERGENCY_CARD)==false))
            {
                statusMessage="Lift 2 must be operational or you must have an access card with unused emergency trips to use lift 2";
                return;
            }
            else if((pR!=1 && pR!=4))
            {
                statusMessage="This room does not support floor change";
                return;
            }
            else if(pR==4 && (pF!=2 && pF!=4 && pF!=5))
            {
                statusMessage="This room does not support floor change";
                return;
            }
            return;
        }
        else
        {
           statusMessage="This room does not support floor change";
           return;
        }
        return;
    }
    
}

void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    char start;
    cout<<"Press enter to begin..."<<endl;
    cin.clear();
    cin.ignore(10000, '\n');
    do
    {
        cin.get(start);
        if(start=='\n')
        {
            clearScreen();
            break;
        }
    }
    while(true);
    cout<<"\033[32mWELCOME TO THE LAST TRAIN\033[0m"<<endl;
    this_thread::sleep_for(chrono::seconds(3));
    clearScreen();

    if(hasSaveFile("out/savegame.txt"))
    {
        char savegameAsk;
        cout<<"A saved game was found. Do you want to load into it? [Y/N]"<<endl;
        while(cin>>savegameAsk)
        {
            if(toupper(savegameAsk)=='Y')
            {
                loadGameStateFromFile("out/savegame.txt", playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, objectives, emergencyTripsLeft, roomEntities, entityCounts);
                break;
            }
            else if(toupper(savegameAsk)=='N')
            {
                break;
            }
        }
    }
    

    bool simRunning=true;
    string statusMessage="Enter an action/move or type 'help' for a list of commands.";

    while(simRunning)
    {
        if(energy<=0 || time<=0)
        {
            statusMessage= (energy<=0?"Game over! Energy depleted :(":"Game over! You ran out of time :(");
            objectives[OBJ_MISSION_WON]=false;
            objectives[OBJ_MISSION_FAILED]=true;
            break;
        }
        string playerCommand;
        clearScreen();
        renderDashboard(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, emergencyTripsLeft);
        renderAsciiBuilding(playerFloor, playerRoom);
        renderRoomDetails(playerFloor, playerRoom, roomEntities, entityCounts[playerFloor-1][playerRoom-1]);
        renderObjectivesChecklist(objectives);
        cout<<endl<<"\033[33m"<<statusMessage<<"\033[0m"<<endl;

        int targetFloor=0;
        int targetRoom=0;

        while(cin>>playerCommand)
        {
            if(playerCommand=="collect" || playerCommand=="remove" || playerCommand=="inspect" || playerCommand=="interact" || playerCommand=="exit" || playerCommand=="save" || playerCommand=="help" || playerCommand=="escape")
                break;
            else if(playerCommand.length()==2)
            {
                if(((int)playerCommand[0]-'0'<=5 && (int)playerCommand[0]-'0'>0) && ((int)playerCommand[1]-'0'<=4 && (int)playerCommand[1]-'0'>0))
                {
                    targetFloor=(int)playerCommand[0]-'0';
                    targetRoom=(int)playerCommand[1]-'0';
                    break;
                }
                else
                {
                    cout<<"Invalid input. The floor number must be 1-5 and room must be 1-4"<<endl;
                }
            }
            else
            {
                cout<<"Invalid command. Enter a valid command or type 'help' for a list of commands"<<endl;
                continue;
            }
        }
        if(playerCommand=="exit")
        {
            saveGameStateToFile("out/savegame.txt", playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, objectives, emergencyTripsLeft, roomEntities, entityCounts);
            cout<<"Saving before exiting..."<<endl;
            writeGameSummaryReport("out/game_summary.txt", score,energy, time, objectives, objectives[OBJ_MISSION_WON]);
            this_thread::sleep_for(chrono::seconds(3));
            return;
        }
        else if(playerCommand=="save")
        {
            saveGameStateToFile("out/savegame.txt", playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, objectives, emergencyTripsLeft, roomEntities, entityCounts);
            cout<<"Saving..."<<endl;
            this_thread::sleep_for(chrono::seconds(3));
            statusMessage="Saved successfully!";
            continue;
        }
        else if(targetFloor!=0 && targetRoom!=0)
        {
            bool lift2Operational=objectives[OBJ_FUSE_INSTALLED];
            int objectiveCount=countObjectives(objectives);
            char outConnType;
            if(isDirectlyConnected(playerFloor, playerRoom, targetFloor, targetRoom, horizontalConn, outConnType))
            {
                if(canTraverse(targetFloor, targetRoom, outConnType, inventory, inventoryCount, emergencyTripsLeft, lift2Operational))
                {
                    if(playerFloor==targetFloor && horizontalConn[playerFloor-1][min(playerRoom,targetRoom)-1]==CONN_LOCKED_DOOR && hasItem(inventory, inventoryCount, ENT_MASTER_KEY))
                        handleUseCommand(ENT_MASTER_KEY, playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, objectives);

                    handleMoveCommand(targetFloor, targetRoom, playerFloor, playerRoom, energy, time, horizontalConn, inventory, inventoryCount, emergencyTripsLeft, lift2Operational);
                    statusMessage="Moved to floor "+to_string(targetFloor)+" room "+to_string(targetRoom);
                    continue;
                }
                else
                {
                    getErrorMessage(playerFloor, playerRoom, targetFloor, targetRoom, objectives, objectiveCount, inventory, inventoryCount, horizontalConn, emergencyTripsLeft, statusMessage);
                    continue;
                }
            }
            else
            {
                getErrorMessage(playerFloor, playerRoom, targetFloor, targetRoom, objectives, objectiveCount, inventory, inventoryCount, horizontalConn, emergencyTripsLeft, statusMessage);
                continue;
            }
        }
        else if(playerCommand=="collect")
        {
            if(inventoryCount>=MAX_INVENTORY_CAPACITY)
            {
                statusMessage="Inventory limit reached (10/10)!";
                continue;
            }
            if(entityCounts[playerFloor-1][playerRoom-1]==0)
            {
                statusMessage="No entity in the room";
                continue;
            }
            else if(entityCounts[playerFloor-1][playerRoom-1]==1)
            {
                if(roomEntities[playerFloor-1][playerRoom-1][0]==ENT_CAT)
                {
                    if(!hasItem(inventory, inventoryCount, ENT_CAT_CARRIER))
                    {
                        statusMessage="A cat requires a cat carrier to collect";
                        continue;
                    }
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][0]==ENT_CONTROL_PANEL)
                {
                    statusMessage="This entity is non-collectible";
                    continue;
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][0]==ENT_CABINET_TRAIN_KEY)
                {
                    if(!objectives[OBJ_CABINET_UNLOCKED])
                    {
                        statusMessage="Collecting the train key required unlocking the cabinet first";
                        continue;
                    }
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][0]==ENT_PASSENGER)
                {
                    statusMessage="This entity is non-collectible";
                    continue;
                }
                char itemSymbol=roomEntities[playerFloor-1][playerRoom-1][0];
                if(handleCollectCommand(roomEntities[playerFloor-1][playerRoom-1][0], playerFloor, playerRoom, energy, time, score, roomEntities, entityCounts[playerFloor-1][playerRoom-1], inventory, inventoryCount, objectives))
                {  
                    statusMessage=string("Collected ")+ getEntityName(itemSymbol);
                    continue;
                }
                else
                {
                    statusMessage="The entity is noncollectible";
                    continue;
                }
            }
            else if(entityCounts[playerFloor-1][playerRoom-1]>1)
            {
                int selectItem=0;
                cout<<"Enter the item number you want to collect: ";
                while(cin>>selectItem)
                {
                    if(selectItem<=entityCounts[playerFloor-1][playerRoom-1] && selectItem>0)
                        break;
                    else
                        cout<<"Enter a valid number: "<<endl;
                }
                if(cin.fail())
                {
                    cin.clear();
                    cin.ignore(10000, '\n');
                    statusMessage="Invalid input! Please enter a number";
                    continue;
                }
                if(roomEntities[playerFloor-1][playerRoom-1][selectItem-1]==ENT_CAT)
                {
                    if(!hasItem(inventory, inventoryCount, ENT_CAT_CARRIER))
                    {
                        statusMessage="A cat requires a cat carrier to collect";
                        continue;
                    }
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][selectItem-1]==ENT_CONTROL_PANEL)
                {
                    statusMessage="This entity is non-collectible";
                    continue;
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][selectItem-1]==ENT_CABINET_TRAIN_KEY)
                {
                    if(!objectives[OBJ_CABINET_UNLOCKED])
                    {
                        statusMessage="Collecting the train key required unlocking the cabinet first";
                        continue;
                    }
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][selectItem-1]==ENT_PASSENGER)
                {
                    statusMessage="This entity is non-collectible";
                    continue;
                }
                char itemSymbol=roomEntities[playerFloor-1][playerRoom-1][selectItem-1];
                if(handleCollectCommand(roomEntities[playerFloor-1][playerRoom-1][selectItem-1], playerFloor, playerRoom, energy, time, score, roomEntities, entityCounts[playerFloor-1][playerRoom-1], inventory, inventoryCount, objectives))
                {  
                    statusMessage=string("Collected ")+ getEntityName(itemSymbol);
                    continue;
                }
                else
                {
                    statusMessage="The entity is noncollectible";
                    continue;
                }
            }
        }
        else if(playerCommand=="inspect")
        {
            if(objectives[OBJ_CLUE_4] && objectives[OBJ_CLUE_2] && objectives[OBJ_CLUE_7])
            {
                statusMessage="All clues have already been found. Nothing left to inspect";
                continue;
            }
            bool clue2=false, clue4=false, clue7=false;

            for(int i=0; i<entityCounts[playerFloor-1][playerRoom-1]; i++)
            {
                if(roomEntities[playerFloor-1][playerRoom-1][i]==ENT_CLUE_2)
                    clue2=true;
                else if(roomEntities[playerFloor-1][playerRoom-1][i]==ENT_CLUE_4)
                    clue4=true;
                else if(roomEntities[playerFloor-1][playerRoom-1][i]==ENT_CLUE_7)
                    clue7=true;
            }
            if(!clue2 && !clue4 && !clue7)
            {
                statusMessage="No clue found in the room";
                continue;
            }
            else
            {
                statusMessage="Clues found:";
                if(clue2)
                    statusMessage+=" 2";
                if(clue4)
                    statusMessage+=" 4";
                if(clue7)
                    statusMessage+=" 7";
            }
            handleInspectCommand(playerFloor, playerRoom, energy, time, roomEntities, entityCounts[playerFloor-1][playerRoom-1], objectives, score);
            continue;
        }
        else if(playerCommand=="interact")
        {
            if(entityCounts[playerFloor-1][playerRoom-1]==0)
            {
                statusMessage="No entity in the room";
                continue;
            }
            bool passenger=false, cabinet=false, panel=false;
            for(int i=0; i<entityCounts[playerFloor-1][playerRoom-1]; i++)
            {
                if(roomEntities[playerFloor-1][playerRoom-1][i]==ENT_PASSENGER)
                {
                    passenger=true;
                    break;
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][i]==ENT_CABINET_TRAIN_KEY)
                {
                    cabinet=true;
                    break;
                }
                else if(roomEntities[playerFloor-1][playerRoom-1][i]==ENT_CONTROL_PANEL)
                {
                    panel=true;
                    break;
                }
            }
            if(passenger)
            {
                cout<<"Passenger found in the room..."<<endl;
                if(objectives[OBJ_PASSENGER_RESCUED])
                {
                    statusMessage="Passenger already rescued";
                    continue;
                }
                else
                {
                    if(hasItem(inventory, inventoryCount, ENT_MEDICAL_KIT))
                    {
                        statusMessage="Passenger rescued!";
                        objectives[OBJ_PASSENGER_RESCUED]=true;
                        applyScoreDelta(score, SCORE_RESCUE_PASSENGER);
                        removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT);
                        continue;
                    }
                    statusMessage="You can rescue the passenger using a medical kit";
                    continue;
                }
            }
            else if(cabinet)
            {
                if(objectives[OBJ_CABINET_UNLOCKED])
                {
                    statusMessage="Cabinet is already unlocked. You can collect the item inside";
                    continue;
                }
                string code;
                cout<<"A cabinet! Enter the secret 3-digit code to unlock: ";
                while(cin>>code)
                {
                    if(code.length()!=3)
                    {
                        cout<<"The code must be 3-digit! Re-enter: ";
                    }
                    else
                    {
                        if((code[0]>='0'&& code[0]<='9') && (code[1]>='0' && code[1]<='9') && (code[2] >='0' && code[2] <='9'))
                            break;
                        else
                            cout<<"Enter only numbers! Re-enter: ";
                    }
                }
                if(handleUnlockCabinetCommand(code.c_str(), playerFloor, playerRoom, objectives, score, roomEntities, entityCounts[playerFloor-1][playerRoom-1]))
                {
                    statusMessage="The cabinet unlocked!";
                    continue;
                }
                else
                {
                    statusMessage="Wrong code!";
                    continue;
                }
            }
            else if(panel)
            {
                if(objectives[OBJ_FUSE_INSTALLED])
                {
                    statusMessage="Fuse is already installed. Lift 2 is operational";
                    continue;
                }

                if(hasItem(inventory, inventoryCount, ENT_FUSE))
                {
                    statusMessage="Fuse installed in the control panel!";
                    handleUseCommand(ENT_FUSE, playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, objectives);
                    continue;
                }
                else
                {
                    statusMessage="You need a fuse to install at the terminal";
                    continue;
                }
            }
            else
            {
                statusMessage="No interactable entities in the room";
                continue;
            }
        }
        else if(playerCommand=="help")
        {
            commandListPrint();
            cout<<"Press enter to return to game..."<<endl;
            cin.ignore(10000, '\n');
            do
            {
                cin.get(start);
                if(start=='\n')
                {
                    clearScreen();
                    break;
                }
            }
            while(true);
            continue;
        }
        else if(playerCommand=="remove")
        {
            if(inventoryCount==0)
            {
                statusMessage="You have no item in the inventory";
                continue;
            }
            int itemNumber;
            cout<<"Enter the number of item (from your inventory) you want to remove: ";
            while(cin>>itemNumber)
            {
                if(itemNumber>0 && itemNumber<=inventoryCount)
                    break;
                else
                {
                    cout<<"Enter a valid number (1-"<<inventoryCount<<"): ";
                }
            }
            if(cin.fail())
            {
                cin.clear();
                cin.ignore(10000, '\n');
                statusMessage="Invalid input! Please enter a number";
                continue;
            }
            statusMessage="Item removed!";
            removeItem(inventory, inventoryCount, inventory[itemNumber-1]);
            continue;
        }
        else if(playerCommand=="escape")
        {
            if(playerFloor!=5 || playerRoom!=2)
            {
                statusMessage="Can not escape from this room";
                continue;
            }
            if(objectives[OBJ_TRAIN_KEY])
            {
                applyScoreDelta(score, SCORE_PREPARE_TRAIN);
                statusMessage="Boarded the train! You Escaped!";
                objectives[OBJ_MISSION_WON]=true;
                applyScoreDelta(score, SCORE_MISSION_VICTORY);
                objectives[OBJ_MISSION_FAILED]=false;
                break;
            }
            else
            {
                statusMessage="You need a train key to prepare and board the train";
                continue;
            }
        }
    }
    cout<<statusMessage<<endl;
    writeGameSummaryReport("out/game_summary.txt", score, energy, time, objectives, objectives[OBJ_MISSION_WON]);
    return;
}