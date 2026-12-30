#include <string.h>
#include <math.h>
#include <tamtypes.h>
#include <math3d.h>

static void unit(MATRIX m) { memset(m,0,sizeof(MATRIX)); m[0]=m[5]=m[10]=m[15]=1.0f; }
static void mul(MATRIX out, const MATRIX a, const MATRIX b) {
    MATRIX r; int i,j,k;
    memset(r,0,sizeof(r));
    for(i=0;i<4;i++) for(k=0;k<4;k++) for(j=0;j<4;j++)
        r[4*i+k] += a[4*i+j]*b[4*j+k];
    memcpy(out,r,sizeof(r));
}
static void rotate(MATRIX out, const MATRIX in, const VECTOR r) {
    MATRIX a,b; unit(a);
    a[0]=cosf(r[2]); a[1]=sinf(r[2]); a[4]=-sinf(r[2]); a[5]=cosf(r[2]);
    mul(out,in,a);
    unit(a); a[0]=cosf(r[1]); a[2]=-sinf(r[1]); a[8]=sinf(r[1]); a[10]=cosf(r[1]);
    mul(out,out,a);
    unit(a); a[5]=cosf(r[0]); a[6]=sinf(r[0]); a[9]=-sinf(r[0]); a[10]=cosf(r[0]);
    mul(out,out,a);
}
void create_local_world(MATRIX out, VECTOR t, VECTOR r) {
    MATRIX a; unit(out); rotate(out,out,r); unit(a); a[12]=t[0];a[13]=t[1];a[14]=t[2];mul(out,out,a);
}
