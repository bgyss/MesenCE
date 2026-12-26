//3D graphics: 96 moving triangles and squares, some of them translucent
#include "nds.h"

static u32 seed = 12345;
static int Random(int range)
{
	seed = seed * 1103515245 + 12345;
	return (int)((seed >> 16) & 0x7FFF) % range;
}

static struct
{
	int x, y, z;
	int speedX, speedY;
	int size;
	u16 color;
	u8 alpha;
} shapes[96];

static void Vertex(int x, int y, int z)
{
	R32(0x0400048C) = (x & 0xFFFF) | (y << 16);
	R32(0x0400048C) = z & 0xFFFF;
}

int main(void)
{
	R16(0x04000304) = 0x820F;
	R32(0x04000000) = 0x00010108; //Mode 0, BG0 = 3D
	R32(0x04001000) = 0x00010000;
	R16(0x05000400) = 0x3DEF;
	R32(0x04000600) = 0x8000;
	R16(0x04000060) = 0x0018; //Translucent polygons, smooth edges
	R32(0x04000350) = 0x3F1F0000 | 0x2108;
	R16(0x04000354) = 0x7FFF;
	R32(0x04000580) = 0xBFFF0000;
	R32(0x04000440) = 0;
	R32(0x04000454) = 0;
	R32(0x04000440) = 2;
	R32(0x04000454) = 0;

	for(int i = 0; i < 96; i++) {
		shapes[i].x = Random(8000) - 4000;
		shapes[i].y = Random(8000) - 4000;
		shapes[i].z = Random(7000) - 3500;
		shapes[i].speedX = Random(200) - 100;
		shapes[i].speedY = Random(200) - 100;
		shapes[i].size = 300 + Random(1500);
		shapes[i].color = Random(0x7FFF);
		shapes[i].alpha = i & 1 ? 31 : 8 + Random(20);
	}

	EACH_FRAME
	{
		WAIT_FRAME;
		RESULT9[0]++;
		for(int i = 0; i < 96; i++) {
			shapes[i].x += shapes[i].speedX;
			shapes[i].y += shapes[i].speedY;
			if(shapes[i].x < -4000 || shapes[i].x > 4000) {
				shapes[i].speedX = -shapes[i].speedX;
			}
			if(shapes[i].y < -4000 || shapes[i].y > 4000) {
				shapes[i].speedY = -shapes[i].speedY;
			}

			int x = shapes[i].x, y = shapes[i].y, z = shapes[i].z, size = shapes[i].size;
			R32(0x040004A4) = 0x000000C0 | (shapes[i].alpha << 16) | ((i & 63) << 24);
			R32(0x04000500) = (i >> 1) & 1;
			R32(0x04000480) = shapes[i].color;
			Vertex(x, y, z);
			R32(0x04000480) = shapes[i].color ^ 0x1F;
			Vertex(x + size, y, z + size / 2);
			R32(0x04000480) = shapes[i].color ^ 0x3E0;
			Vertex(x + size, y + size, z);
			if((i >> 1) & 1) {
				R32(0x04000480) = shapes[i].color ^ 0x7C00;
				Vertex(x, y + size, z - size / 2);
			}
			R32(0x04000504) = 0;
		}
		RESULT9[1] = R32(0x04000604); //Number of polygons and vertices
		R32(0x04000540) = 0;
	}
}
