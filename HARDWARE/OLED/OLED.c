#include "oled.h"
#include "olediic.h"
#include "word.h"

u8 OLED_GRAM[144][8];

/***************************************************
Function:OLED of Init
***************************************************/
void OLED_Init(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
 	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);	  //EnableAport clock
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11|GPIO_Pin_12;	  //PA11->IIC_SCL  PA12->IIC_SDA
 	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD; 		    //Push-pull output
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;       //speeddeg50MHz
 	GPIO_Init(GPIOA, &GPIO_InitStructure);	                //InitPA1,PA2
 	GPIO_SetBits(GPIOA,GPIO_Pin_11|GPIO_Pin_12);              //PA1,PA2set high

	OLED_WR_Byte(0xAE,OLED_CMD);//---DisableOLEDpanel
	OLED_WR_Byte(0x00,OLED_CMD);//---Setlower column address
	OLED_WR_Byte(0x10,OLED_CMD);//---Sethigher column address
	OLED_WR_Byte(0x40,OLED_CMD);//---Set display start line, map RAMRAMdisplay start line (0x00~0x3F)
	OLED_WR_Byte(0x81,OLED_CMD);//---SetcontrastControlregister
	OLED_WR_Byte(0xCF,OLED_CMD);//---Setbrightnessdeg
	OLED_WR_Byte(0xA1,OLED_CMD);//---Setsegment/column mapping     0xa0left-right reversed 0xa1Normal
	OLED_WR_Byte(0xC8,OLED_CMD);//---SetCOMcolumn/line scan direction   0xc0up-down reversed 0xc8Normal
	OLED_WR_Byte(0xA6,OLED_CMD);//---SetNormalDisplay
	OLED_WR_Byte(0xA8,OLED_CMD);//---Setmultiplex ratio (1to64)
	OLED_WR_Byte(0x3f,OLED_CMD);//---1/64duty
	OLED_WR_Byte(0xD3,OLED_CMD);//---Set display offsetRAMcounter (0x00~0x3F)
	OLED_WR_Byte(0x00,OLED_CMD);//---no offset
	OLED_WR_Byte(0xd5,OLED_CMD);//---Set display clock divide ratio/oscillator frequency
	OLED_WR_Byte(0x80,OLED_CMD);//---sSet divide ratio, clock =100frames/sec
	OLED_WR_Byte(0xD9,OLED_CMD);//---Setprecharge period
	OLED_WR_Byte(0xF1,OLED_CMD);//---Set precharge to15 clocks, discharge =1clock
	OLED_WR_Byte(0xDA,OLED_CMD);//---SetcomCOM pin hardware config
	OLED_WR_Byte(0x12,OLED_CMD);//---
	OLED_WR_Byte(0xDB,OLED_CMD);//---Set vcomh
	OLED_WR_Byte(0x30,OLED_CMD);//---SetVCOMdeselect level
	OLED_WR_Byte(0x20,OLED_CMD);//---Set page addressing mode  (0x00/0x01/0x02)
	OLED_WR_Byte(0x02,OLED_CMD);//---
	OLED_WR_Byte(0x8D,OLED_CMD);//---Set charge pump/disable
	OLED_WR_Byte(0x14,OLED_CMD);//---Set(0x10)disable
	OLED_Clear();
	OLED_WR_Byte(0xAF,OLED_CMD);
}


/**************************************************
Function:Send one byte
Params:mode:data/command flag 
        0means command
        1means data
**************************************************/
void OLED_WR_Byte(u8 dat,u8 mode)
{
	I2C_Start();
	Send_Byte(0x78);
	I2C_WaitAck();
	if(mode){Send_Byte(0x40);}
  else{Send_Byte(0x00);}
	I2C_WaitAck();
	Send_Byte(dat);
	I2C_WaitAck();
	I2C_Stop();
}


/**************************************************
Function:Invert screen display
Params:i=0:NormalDisplay;
         i=1:Inverted display-----blue->black, black->blue                      
**************************************************/
void OLED_ColorTurn(u8 i)
{
	if(i==0)
		{
			OLED_WR_Byte(0xA6,OLED_CMD);//NormalDisplay
		}
	if(i==1)
		{
			OLED_WR_Byte(0xA7,OLED_CMD);//Inverted display
		}
}


/**************************************************
Function:Screen rotation180deg
Params:i=0:NormalDisplay
         i=1:Inverted display
**************************************************/
void OLED_DisplayTurn(u8 i)
{
	if(i==0)
		{
			OLED_WR_Byte(0xC8,OLED_CMD);//NormalDisplay
			OLED_WR_Byte(0xA1,OLED_CMD);
		}
	if(i==1)
		{
			OLED_WR_Byte(0xC0,OLED_CMD);//Inverted display
			OLED_WR_Byte(0xA0,OLED_CMD);
		}
}


/**************************************************
Function:EnableOLEDDisplay
**************************************************/
void OLED_DisPlay_On(void)
{
	OLED_WR_Byte(0x8D,OLED_CMD);//Charge pump enable
	OLED_WR_Byte(0x14,OLED_CMD);//Enable charge pump
	OLED_WR_Byte(0xAF,OLED_CMD);//Turn on screen
}


/**************************************************
Function:DisableOLEDDisplay
**************************************************/
void OLED_DisPlay_Off(void)
{
	OLED_WR_Byte(0x8D,OLED_CMD);//Charge pump enable
	OLED_WR_Byte(0x10,OLED_CMD);//Disable charge pump
	OLED_WR_Byte(0xAE,OLED_CMD);//Turn off screen
}


/**************************************************
Function:Update GRAM toOLED(i.e. refresh just-written data,Refresh screen)
**************************************************/
void OLED_Refresh(void)
{
	u8 i,n;
	for(i=0;i<8;i++)
	{
		OLED_WR_Byte(0xb0+i,OLED_CMD); //Set row start address
		OLED_WR_Byte(0x00,OLED_CMD);   //Set low column start address
		OLED_WR_Byte(0x10,OLED_CMD);   //Set high column start address
		I2C_Start();
		Send_Byte(0x78);
		I2C_WaitAck();
		Send_Byte(0x40);
		I2C_WaitAck();
		for(n=0;n<128;n++)
		{
			Send_Byte(OLED_GRAM[n][i]);
			I2C_WaitAck();
		}
		I2C_Stop();
  }
}
/***************************************************
Function:clearOLEDscreen
***************************************************/
void OLED_Clear(void)
{
	u8 i,n;
	for(i=0;i<8;i++)
	{
	   for(n=0;n<128;n++)
			{
			 OLED_GRAM[n][i]=0;//Clear all data
			}
  }
	OLED_Refresh();//Update display
}


/***************************************************
Function:At specified (x,y) coordinate, draw a point
Params:
        x:0-127
        y:0-63
        t:1:Fill;  0:Clear
***************************************************/
void OLED_DrawPoint(u8 x,u8 y,u8 t)
{
	u8 i,m,n;
	i=y/8;
	m=y%8;
	n=1<<m;
	if(t){OLED_GRAM[x][i]|=n;}
	else
	{
		OLED_GRAM[x][i]=~OLED_GRAM[x][i];
		OLED_GRAM[x][i]|=n;
		OLED_GRAM[x][i]=~OLED_GRAM[x][i];
	}
}


/****************************************************
Function:from(x1,y1)to(x2,y2)draw a line
Params:
        x1,x2:0-127
        y1,y2:0-63
        mode:1:Fill  0:Clear
*****************************************************/
void OLED_DrawLine(u8 x1,u8 y1,u8 x2,u8 y2,u8 mode)
{
	u16 t; 
	int xerr=0,yerr=0,delta_x,delta_y,distance;
	int incx,incy,uRow,uCol;
	delta_x=x2-x1; //Compute coordinate increment 
	delta_y=y2-y1;
	uRow=x1;//Line start coordinate
	uCol=y1;
	if(delta_x>0)incx=1; //Set single-step direction 
	else if (delta_x==0)incx=0;//Vertical line 
	else {incx=-1;delta_x=-delta_x;}
	if(delta_y>0)incy=1;
	else if (delta_y==0)incy=0;//Horizontal line 
	else {incy=-1;delta_y=-delta_x;}
	if(delta_x>delta_y)distance=delta_x; //Select main increment axis 
	else distance=delta_y;
	for(t=0;t<distance+1;t++)
	{
		OLED_DrawPoint(uRow,uCol,mode);//draw point
		xerr+=delta_x;
		yerr+=delta_y;
		if(xerr>distance)
		{
			xerr-=distance;
			uRow+=incx;
		}
		if(yerr>distance)
		{
			yerr-=distance;
			uCol+=incy;
		}
	}
}


/****************************************************
Function:by(x,y) as center,r as radius, draw a circle
Params:
        x:0-127
        y:0-63
*****************************************************/
void OLED_DrawCircle(u8 x,u8 y,u8 r)
{
	int a, b,num;
    a = 0;
    b = r;
    while(2 * b * b >= r * r)      
    {
        OLED_DrawPoint(x + a, y - b,1);
        OLED_DrawPoint(x - a, y - b,1);
        OLED_DrawPoint(x - a, y + b,1);
        OLED_DrawPoint(x + a, y + b,1);
 
        OLED_DrawPoint(x + b, y + a,1);
        OLED_DrawPoint(x + b, y - a,1);
        OLED_DrawPoint(x - b, y - a,1);
        OLED_DrawPoint(x - b, y + a,1);
        
        a++;
        num = (a * a + b * b) - r*r;//Compute distance from center
        if(num > 0)
        {
            b--;
            a--;
        }
    }
}


/****************************************************
Function:at(x,y) display a char,including partial chars
Params:
        x:0-127
        y:0-63
        size:Select font:6*8  6*12  8*16  12*24
        mode:0:Inverted display  1:NormalDisplay
*****************************************************/
void OLED_ShowChar(u8 x,u8 y,u8 chr,u8 size1,u8 mode)
{
	u8 i,m,temp,size2,chr1;
	u8 x0=x,y0=y;
	if(size1==8)size2=6;
	else size2=(size1/8+((size1%8)?1:0))*(size1/2);  //Get bytes per character in font
	chr1=chr-' ';  //Compute offset value
	for(i=0;i<size2;i++)
	{
		if(size1==8)
			  {temp=asc2_0806[chr1][i];} //Call0806font
		else if(size1==12)
        {temp=asc2_1206[chr1][i];} //Call1206font
		else if(size1==16)
        {temp=asc2_1608[chr1][i];} //Call1608font
		else if(size1==24)
        {temp=asc2_2412[chr1][i];} //Call2412font
		else return;
		for(m=0;m<8;m++)
		{
			if(temp&0x01)OLED_DrawPoint(x,y,mode);
			else OLED_DrawPoint(x,y,!mode);
			temp>>=1;
			y++;
		}
		x++;
		if((size1!=8)&&((x-x0)==size1/2))
		{x=x0;y0=y0+8;}
		y=y0;
  }
}


/****************************************************
Function:by(x,y) as origin,Display a string
Params:
        x:0-127
        y:0-63
        size:Select font:6*8  6*12  8*16  12*24
        *chr:String start address
        mode:0:Inverted display  1:NormalDisplay
*****************************************************/
void OLED_ShowString(u8 x,u8 y,u8 *chr,u8 size1,u8 mode)
{
	while((*chr>=' ')&&(*chr<='~'))//Check for illegal char!
	{
		OLED_ShowChar(x,y,*chr,size1,mode);
		if(size1==8)x+=6;
		else x+=size1/2;
		chr++;
  }
}


/****************************************************
Function:computem^n,i.e.m*m*m*m*m*m*m*m*m*m*m*m*m....(n)
Params:
        m:base
        n:exponent
*****************************************************/
u32 OLED_Pow(u8 m,u8 n)
{
	u32 result=1;
	while(n--)
	{
	  result*=m;
	}
	return result;
}


/****************************************************
Function:by(x.y)Display number at coordinate
Params:
        x:0-127
        y:0-63
        num :Number to display
        len :Digit count
        size:Font size
        mode:0,Inverted display;1,NormalDisplay
*****************************************************/
void OLED_ShowNum(u8 x,u8 y,u32 num,u8 len,u8 size1,u8 mode)
{
	u8 t,temp,m=0;
	if(size1==8)m=2;
	for(t=0;t<len;t++)
	{
		temp=(num/OLED_Pow(10,len-t-1))%10;
			if(temp==0)
			{
				OLED_ShowChar(x+(size1/2+m)*t,y,'0',size1,mode);
      }
			else 
			{
			  OLED_ShowChar(x+(size1/2+m)*t,y,temp+'0',size1,mode);
			}
  }
}


/****************************************************
Function:by(x.y)Display Chinese char at coordinate
Params:
        x:0-127
        y:0-63
        num :Char index
        size:Font size
        mode:0,Inverted display;1,NormalDisplay
*****************************************************/
void OLED_ShowChinese(u8 x,u8 y,u8 num,u8 size1,u8 mode)
{
	u8 m,temp;
	u8 x0=x,y0=y;
	u16 i,size3=(size1/8+((size1%8)?1:0))*size1;  //Get bytes per character in font
	for(i=0;i<size3;i++)
	{
		if(size1==16)
				{temp=Hzk1[num][i];}//Call16*16font
		else if(size1==24)
				{temp=Hzk2[num][i];}//Call24*24font
		else if(size1==32)       
				{temp=Hzk3[num][i];}//Call32*32font
		else if(size1==64)
				{temp=Hzk4[num][i];}//Call64*64font
		else return;
		for(m=0;m<8;m++)
		{
			if(temp&0x01)OLED_DrawPoint(x,y,mode);
			else OLED_DrawPoint(x,y,!mode);
			temp>>=1;
			y++;
		}
		x++;
		if((x-x0)==size1)
		{x=x0;y0=y0+8;}
		y=y0;
	}
}


/****************************************************
Function:Number of Chinese chars(scrollDisplay)
Params:
        num Number of Chinese chars
        space Interval per scroll
        mode:0,Inverted display;1,NormalDisplay
*****************************************************/
void OLED_ScrollDisplay(u8 num,u8 space,u8 mode)
{
	u8 i,n,t=0,m=0,r;
	while(1)
	{
		if(m==0)
		{
	    OLED_ShowChinese(128,24,t,16,mode); //Write a char intoOLED_GRAM[][]arraymid
			t++;
		}
		if(t==num)
			{
				for(r=0;r<16*space;r++)      //Displayinterval
				 {
					for(i=1;i<144;i++)
						{
							for(n=0;n<8;n++)
							{
								OLED_GRAM[i-1][n]=OLED_GRAM[i][n];
							}
						}
           OLED_Refresh();
				 }
        t=0;
      }
		m++;
		if(m==16){m=0;}
		for(i=1;i<144;i++)   //Implement shift-left
		{
			for(n=0;n<8;n++)
			{
				OLED_GRAM[i-1][n]=OLED_GRAM[i][n];
			}
		}
		OLED_Refresh();
	}
}


/****************************************************
Function:by(x,y)Display image at coordinate (Image bitmap stored inbmp.h)
Params:
         x,y: start coordinate
         sizex:Image length
         sizey:Image width
         BMP[]: image array to write
         mode:0,Inverted display;1,NormalDisplay
*****************************************************/
void OLED_ShowPicture(u8 x,u8 y,u8 sizex,u8 sizey,u8 BMP[],u8 mode)
{
	u16 j=0;
	u8 i,n,temp,m;
	u8 x0=x,y0=y;
	sizey=sizey/8+((sizey%8)?1:0);
	for(n=0;n<sizey;n++)
	{
		 for(i=0;i<sizex;i++)
		 {
				temp=BMP[j];
				j++;
				for(m=0;m<8;m++)
				{
					if(temp&0x01)OLED_DrawPoint(x,y,mode);
					else OLED_DrawPoint(x,y,!mode);
					temp>>=1;
					y++;
				}
				x++;
				if((x-x0)==sizex)
				{
					x=x0;
					y0=y0+8;
				}
				y=y0;
     }
	 }
}

void OLED_ShowFloat(u8 x,u8 y,float num,u8 len,u8 size,u8 mode)
{
	float Abs_num;
	int unit,tens,hundreds,one_decimal,two_decimal;
	Abs_num = My_abs(num);
	hundreds = (int)Abs_num/100;    					//Get hundreds digit
	tens = ((int)Abs_num/10) % 10;  					//Get tens digit
  unit = Abs_num-hundreds*100	-tens*10;   	//Get ones digit
	one_decimal=((Abs_num-(int)Abs_num))*10;
	two_decimal=(int)((Abs_num-(int)Abs_num)*100)%10;
	if(num>=0)
	{
	OLED_ShowChar(x,y,'+',size,mode);
	OLED_ShowNum(x+8,y,hundreds,1,size,mode);
	OLED_ShowNum(x+16,y,tens,1,size,mode);
	OLED_ShowNum(x+24,y,unit,1,size,mode);
	OLED_ShowChar(x+32,y,'.',size,mode);
	OLED_ShowNum(x+40,y,one_decimal,1,size,mode);
	OLED_ShowNum(x+48,y,two_decimal,1,size,mode);
	OLED_Refresh();
	}
	else if(num<0)
	{
	OLED_ShowChar(x,y,'-',size,mode);
	OLED_ShowNum(x+8,y,hundreds,1,size,mode);
	OLED_ShowNum(x+16,y,tens,1,size,mode);
	OLED_ShowNum(x+24,y,unit,1,size,mode);
	OLED_ShowChar(x+32,y,'.',size,mode);
	OLED_ShowNum(x+40,y,one_decimal,1,size,mode);
	OLED_ShowNum(x+48,y,two_decimal,1,size,mode);
	OLED_Refresh();
	}
}


float My_abs(float a)
{
	if(a>=0) return a;
	else return(-a);
}
