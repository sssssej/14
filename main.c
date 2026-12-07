//
//  main.c
//  SMMarble
//
//  Created by Juyeop Kim on 2023/11/05.
//

#include <time.h>
#include <string.h>
#include "smm_object.h"
#include "smm_database.h"
#include "smm_common.h"

#define BOARDFILEPATH "marbleBoardConfig.txt"
#define FOODFILEPATH "marbleFoodConfig.txt"
#define FESTFILEPATH "marbleFestivalConfig.txt"


//board configuration parameters
static int board_nr;
static int food_nr;
static int festival_nr;


//player 정보 구조체
typedef struct player {
    char name[MAX_CHARNAME];    //플레이어 이름
    int position;               //현재 위치 (노드 번호)
    int energy;                 //현재 에너지
    int accumCredit;            //누적 학점
    int flag_graduate;          //졸업 여부
    int flag_experiment;        //실험중 여부
    int expThreshold;           //실험 성공 기준값
} smmPlayer_t;

static smmPlayer_t* smm_players = NULL;    //플레이어 수 입력 후 동적 할당
static int player_nr;


//function prototypes
int isGraduated(void); //check if any player is graduated
void generatePlayers(int n, int initEnergy); //generate a new player
void printGrades(int player); //print grade history of the player
void goForward(int player, int step); //make player go "step" steps on the board (check if player is graduated)
void printPlayerStatus(void); //print all player status at the beginning of each turn
smmGrade_e takeLecture(int player, char *lectureName, int credit); //take the lecture (insert a grade of the player)
void* findGrade(int player, char *lectureName); //find the grade from the player's grade history
void actionNode(int player);
void doExperiment(int player);
int rolldie(int player);


//입력 버퍼에 남은 문자들을 줄 끝까지 비움 (fflush(stdin) 대용, 모든 OS에서 동작)
static void flushInput(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

//특정 유형의 첫 번째 노드 위치를 찾음 (없으면 -1)
static int findNodeByType(int type)
{
    int i;
    for (i=0; i<board_nr; i++)
    {
        if (smmObj_getNodeType(smmdb_getData(LISTNO_NODE, i)) == type)
            return i;
    }
    return -1;
}



//졸업한 플레이어 번호 반환 (없으면 -1)
int isGraduated(void)
{
    int i;
    for (i=0; i<player_nr; i++)
    {
        if (smm_players[i].flag_graduate == 1)
            return i;
    }
    return -1;
}


//플레이어 생성 : 이름 입력 및 초기화
void generatePlayers(int n, int initEnergy)
{
    int i;

    smm_players = (smmPlayer_t*)malloc(n*sizeof(smmPlayer_t));
    if (smm_players == NULL)
    {
        printf("[ERROR] failed to allocate memory for players\n");
        exit(1);
    }

    for (i=0; i<n; i++)
    {
        printf("플레이어 %i의 이름을 입력하세요 : ", i+1);
        scanf("%199s", smm_players[i].name);
        flushInput();

        smm_players[i].position = 0;
        smm_players[i].energy = initEnergy;
        smm_players[i].accumCredit = 0;
        smm_players[i].flag_graduate = 0;
        smm_players[i].flag_experiment = 0;
        smm_players[i].expThreshold = 0;
    }
}


//플레이어의 수강 이력 출력
void printGrades(int player)
{
    int i;
    int len = smmdb_len(LISTNO_OFFSET_GRADE + player);
    void* gradePtr;

    printf("\n  ===== %s의 수강 이력 =====\n", smm_players[player].name);
    if (len == 0)
        printf("  (아직 수강한 강의가 없습니다)\n");

    for (i=0; i<len; i++)
    {
        gradePtr = smmdb_getData(LISTNO_OFFSET_GRADE + player, i);
        printf("  %-20s 학점 : %2i   성적 : %s\n",
               smmObj_getObjectName(gradePtr),
               smmObj_getObjectCredit(gradePtr),
               smmObj_getGradeName(smmObj_getObjectGrade(gradePtr)));
    }
    printf("  =============================\n\n");
}


//step 칸 만큼 이동 (거치는 노드 이름 출력, 집을 지날 때 에너지 보충, 졸업 확인)
void goForward(int player, int step)
{
    int i;
    void* nodePtr;
    smmPlayer_t* p = &smm_players[player];

    printf("  이동 경로 : %s", smmObj_getObjectName(smmdb_getData(LISTNO_NODE, p->position)));

    for (i=0; i<step; i++)
    {
        p->position = (p->position + 1) % board_nr;
        nodePtr = smmdb_getData(LISTNO_NODE, p->position);
        printf(" -> %s", smmObj_getObjectName(nodePtr));

        //집 노드 도착 혹은 통과
        if (smmObj_getNodeType(nodePtr) == SMMNODE_TYPE_HOME)
        {
            p->energy += smmObj_getObjectEnergy(nodePtr);
            printf("(에너지 +%i)", smmObj_getObjectEnergy(nodePtr));

            //졸업 학점을 채우고 집에 오면 즉시 졸업
            if (p->accumCredit >= GRADUATE_CREDIT)
            {
                p->flag_graduate = 1;
                printf("\n  %s 졸업 학점(%i)을 채우고 집에 도착했습니다!\n", p->name, GRADUATE_CREDIT);
                return;
            }
        }
    }
    printf("\n");
}


//턴 시작 시 모든 플레이어 상태 출력
void printPlayerStatus(void)
{
    int i;
    void* nodePtr;

    printf("\n---------------------------- PLAYER STATUS ----------------------------\n");
    for (i=0; i<player_nr; i++)
    {
        nodePtr = smmdb_getData(LISTNO_NODE, smm_players[i].position);
        printf(" %-12s | 위치 : %2i(%s) | 실험중 : %s | 누적학점 : %2i | 에너지 : %i\n",
               smm_players[i].name,
               smm_players[i].position,
               smmObj_getObjectName(nodePtr),
               smm_players[i].flag_experiment ? "O" : "X",
               smm_players[i].accumCredit,
               smm_players[i].energy);
    }
    printf("-----------------------------------------------------------------------\n");
}


//강의 수강 : 랜덤 성적을 만들어 수강 이력 리스트에 저장
smmGrade_e takeLecture(int player, char *lectureName, int credit)
{
    smmGrade_e grade = (smmGrade_e)(rand() % smmObj_getGradeNr());
    void* gradePtr;

    gradePtr = smmObj_genObject(lectureName, SMMOBJ_TYPE_GRADE, SMMNODE_TYPE_LECTURE, credit, 0, grade);
    smmdb_addTail(LISTNO_OFFSET_GRADE + player, gradePtr);

    smm_players[player].accumCredit += credit;

    return grade;
}


//수강 이력에서 강의 찾기 (없으면 NULL)
void* findGrade(int player, char *lectureName)
{
    int i;
    int len = smmdb_len(LISTNO_OFFSET_GRADE + player);
    void* gradePtr;

    for (i=0; i<len; i++)
    {
        gradePtr = smmdb_getData(LISTNO_OFFSET_GRADE + player, i);
        if (strcmp(smmObj_getObjectName(gradePtr), lectureName) == 0)
            return gradePtr;
    }
    return NULL;
}


int rolldie(int player)
{
    int c;
    printf(" [%s] Press any key to roll a die (press g to see grade): ", smm_players[player].name);
    c = getchar();
    if (c != '\n' && c != EOF)
        flushInput();

    if (c == 'g' || c == 'G')
        printGrades(player);

    return (rand()%MAX_DIE + 1);
}


//실험중 상태일 때 : 주사위를 굴려 기준값 이상이면 실험 종료
void doExperiment(int player)
{
    smmPlayer_t* p = &smm_players[player];
    void* labPtr = smmdb_getData(LISTNO_NODE, p->position);
    int die_result;

    printf(" %s은(는) 실험중입니다. (성공 기준값 : %i 이상)\n", p->name, p->expThreshold);
    die_result = rolldie(player);

    p->energy -= smmObj_getObjectEnergy(labPtr);
    printf("  주사위 : %i, 실험 에너지 -%i (현재 에너지 : %i)\n",
           die_result, smmObj_getObjectEnergy(labPtr), p->energy);

    if (die_result >= p->expThreshold)
    {
        p->flag_experiment = 0;
        printf("  실험 성공! 다음 턴부터 다시 이동할 수 있습니다.\n");
    }
    else
    {
        printf("  실험 실패... 실험실에 머무릅니다.\n");
    }
}


//action code when a player stays at a node
void actionNode(int player)
{
    smmPlayer_t* p = &smm_players[player];
    void* nodePtr = smmdb_getData(LISTNO_NODE, p->position);
    int type = smmObj_getNodeType(nodePtr);
    char* nodeName = smmObj_getObjectName(nodePtr);
    int credit = smmObj_getObjectCredit(nodePtr);
    int energy = smmObj_getObjectEnergy(nodePtr);
    int c;

    printf("  도착 : %s (%s)\n", nodeName, smmObj_getNodeName(type));

    switch(type)
    {
        case SMMNODE_TYPE_LECTURE:
        {
            smmGrade_e grade;

            if (findGrade(player, nodeName) != NULL)
            {
                printf("  이미 수강한 강의입니다.\n");
                break;
            }
            if (p->energy < energy)
            {
                printf("  에너지가 부족해 수강할 수 없습니다. (필요 : %i, 현재 : %i)\n", energy, p->energy);
                break;
            }

            while (1)
            {
                printf("  %s (%i학점, 에너지 %i 소모) - 수강하려면 y, 드랍하려면 n : ", nodeName, credit, energy);
                c = getchar();
                if (c != '\n' && c != EOF)
                    flushInput();
                if (c == 'y' || c == 'Y' || c == 'n' || c == 'N' || c == EOF)
                    break;
            }

            if (c == 'y' || c == 'Y')
            {
                p->energy -= energy;
                grade = takeLecture(player, nodeName, credit);
                printf("  수강 완료! 성적 : %s (누적학점 : %i, 남은 에너지 : %i)\n",
                       smmObj_getGradeName(grade), p->accumCredit, p->energy);
            }
            else
            {
                printf("  강의를 드랍했습니다.\n");
            }
            break;
        }

        case SMMNODE_TYPE_RESTAURANT:
            p->energy += energy;
            printf("  식사를 해서 에너지 +%i (현재 에너지 : %i)\n", energy, p->energy);
            break;

        case SMMNODE_TYPE_LABORATORY:
            //실험 노드를 거쳐 온 경우에만 실험중 상태 (단순 방문은 아무 일 없음)
            printf("  실험중 상태가 아니므로 그냥 둘러봅니다.\n");
            break;

        case SMMNODE_TYPE_HOME:
            //에너지 보충은 goForward()에서 집을 지나는 순간 처리
            printf("  집에서 쉬는 중... (현재 에너지 : %i)\n", p->energy);
            break;

        case SMMNODE_TYPE_EXPERIMENT:
        {
            int labPos = findNodeByType(SMMNODE_TYPE_LABORATORY);
            if (labPos < 0)
            {
                printf("  [WARNING] 보드에 실험실이 없어 실험을 할 수 없습니다.\n");
                break;
            }
            p->flag_experiment = 1;
            p->expThreshold = rand()%MAX_DIE + 1;
            p->position = labPos;
            printf("  실험 시작! %s(으)로 이동합니다. (성공 기준값 : %i 이상)\n",
                   smmObj_getObjectName(smmdb_getData(LISTNO_NODE, labPos)), p->expThreshold);
            break;
        }

        case SMMNODE_TYPE_FOODCHANCE:
        {
            void* foodPtr;
            if (food_nr == 0)
            {
                printf("  음식 카드가 없습니다.\n");
                break;
            }
            printf("  보충 찬스! 아무 키나 누르면 음식 카드를 뽑습니다 : ");
            c = getchar();
            if (c != '\n' && c != EOF)
                flushInput();

            foodPtr = smmdb_getData(LISTNO_FOODCARD, rand()%food_nr);
            p->energy += smmObj_getObjectEnergy(foodPtr);
            printf("  [%s] 에너지 %+i (현재 에너지 : %i)\n",
                   smmObj_getObjectName(foodPtr), smmObj_getObjectEnergy(foodPtr), p->energy);
            break;
        }

        case SMMNODE_TYPE_FESTIVAL:
        {
            void* festPtr;
            if (festival_nr == 0)
            {
                printf("  축제 카드가 없습니다.\n");
                break;
            }
            festPtr = smmdb_getData(LISTNO_FESTCARD, rand()%festival_nr);
            printf("  학교 축제! 미션 : %s\n", smmObj_getObjectName(festPtr));
            printf("  미션을 수행한 뒤 아무 키나 누르세요 : ");
            c = getchar();
            if (c != '\n' && c != EOF)
                flushInput();
            break;
        }

        default:
            break;
    }
}



int main(int argc, const char * argv[]) {
    (void)argc; (void)argv;

    FILE* fp;
    char name[MAX_CHARNAME];
    int type;
    int credit;
    int energy;
    int turn = 0;
    int winner;
    void* objPtr;

    board_nr = 0;
    food_nr = 0;
    festival_nr = 0;
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif
    srand(time(NULL));


    //1. import parameters ---------------------------------------------------------------------------------
    //1-1. boardConfig
    if ((fp = fopen(BOARDFILEPATH,"r")) == NULL)
    {
        printf("[ERROR] failed to open %s. This file should be in the same directory of SMMarble.exe.\n", BOARDFILEPATH);
        getchar();
        return -1;
    }

    printf("Reading board component......\n");
    while (fscanf(fp, "%199s %i %i %i", name, &type, &credit, &energy) == 4) //read a node parameter set
    {
        //store the parameter set
        if (type < 0 || type >= smmObj_getNodeTypeNr())
        {
            printf("[WARNING] wrong node type (%s : %i) - skipped\n", name, type);
            continue;
        }
        objPtr = smmObj_genObject(name, SMMOBJ_TYPE_NODE, type, credit, energy, 0);
        smmdb_addTail(LISTNO_NODE, objPtr);
        printf("  [%2i] %-16s 유형 : %-8s 학점 : %2i 에너지 : %i\n",
               board_nr, name, smmObj_getNodeName(type), credit, energy);
        board_nr++;
    }
    fclose(fp);
    printf("Total number of board nodes : %i\n", board_nr);

    if (board_nr == 0)
    {
        printf("[ERROR] no board node is read!\n");
        return -1;
    }
    if (smmObj_getNodeType(smmdb_getData(LISTNO_NODE, 0)) != SMMNODE_TYPE_HOME)
        printf("[WARNING] the first node should be a home node!\n");



    //2. food card config
    if ((fp = fopen(FOODFILEPATH,"r")) == NULL)
    {
        printf("[ERROR] failed to open %s. This file should be in the same directory of SMMarble.exe.\n", FOODFILEPATH);
        return -1;
    }

    printf("\n\nReading food card component......\n");
    while (fscanf(fp, "%199s %i", name, &energy) == 2) //read a food parameter set
    {
        //store the parameter set
        objPtr = smmObj_genObject(name, SMMOBJ_TYPE_FOOD, 0, 0, energy, 0);
        smmdb_addTail(LISTNO_FOODCARD, objPtr);
        printf("  [%2i] %-12s 에너지 : %i\n", food_nr, name, energy);
        food_nr++;
    }
    fclose(fp);
    printf("Total number of food cards : %i\n", food_nr);



    //3. festival card config
    if ((fp = fopen(FESTFILEPATH,"r")) == NULL)
    {
        printf("[ERROR] failed to open %s. This file should be in the same directory of SMMarble.exe.\n", FESTFILEPATH);
        return -1;
    }

    printf("\n\nReading festival card component......\n");
    while (fscanf(fp, "%199s", name) == 1) //read a festival card string
    {
        //store the parameter set
        objPtr = smmObj_genObject(name, SMMOBJ_TYPE_FEST, 0, 0, 0, 0);
        smmdb_addTail(LISTNO_FESTCARD, objPtr);
        printf("  [%2i] %s\n", festival_nr, name);
        festival_nr++;
    }
    fclose(fp);
    printf("Total number of festival cards : %i\n", festival_nr);



    //2. Player configuration ---------------------------------------------------------------------------------
    printf("\n\n================ 숙명 모두의마블 ================\n");
    do
    {
        //input player number to player_nr
        printf("플레이어 수를 입력하세요 (1~%i) : ", MAX_PLAYER);
        if (scanf("%i", &player_nr) != 1)
            player_nr = 0;
        flushInput();
    }
    while (player_nr < 1 || player_nr > MAX_PLAYER);

    //시작 에너지 = 집(첫 번째 노드)의 보충 에너지
    generatePlayers(player_nr, smmObj_getObjectEnergy(smmdb_getData(LISTNO_NODE, 0)));


    //3. SM Marble game starts ---------------------------------------------------------------------------------
    while (isGraduated() < 0) //is anybody graduated?
    {
        int die_result;

        //4-1. initial printing
        printPlayerStatus();

        //4-2. die rolling (if not in experiment)
        if (smm_players[turn].flag_experiment)
        {
            doExperiment(turn);
        }
        else
        {
            die_result = rolldie(turn);
            printf("  주사위 결과 : %i\n", die_result);

            //4-3. go forward
            goForward(turn, die_result);

            //졸업하면 즉시 종료
            if (smm_players[turn].flag_graduate)
                break;

            //4-4. take action at the destination node of the board
            actionNode(turn);
        }

        //4-5. next turn
        turn = (turn + 1) % player_nr;
    }


    //5. game end ---------------------------------------------------------------------------------
    winner = isGraduated();
    printf("\n\n================ GAME OVER ================\n");
    printf(" %s 졸업! (누적학점 : %i)\n", smm_players[winner].name, smm_players[winner].accumCredit);
    printGrades(winner);

    free(smm_players);

    return 0;
}