#include "sys.h"

void NVIC_Configuration(void)
{

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);	//SetNVICmidpriority group2:2bits preemption priority,2bits subpriority

}
