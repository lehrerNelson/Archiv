#include <stdio.h>
#include <string.h>
#include "libarchiv.h"
int main(void){
    const char *msg="Amai para entende-las!";
    uint8_t seed[ARCHIV_SEED_SIZE], cipher[256], plain[256];
    size_t clen=0, plen=0; int i;
    if(archiv_cipher("Abc123",msg,strlen(msg),cipher,sizeof cipher,&clen,seed)!=ARCHIV_OK)return 1;
    printf("seed: "); for(i=0;i<ARCHIV_SEED_SIZE;i++)printf("%02x",seed[i]); printf("\n");
    printf("cifra (%zu bytes): ",clen); for(i=0;i<16;i++)printf("%02x",cipher[i]); printf("...\n");
    if(archiv_decipher("Abc123",seed,cipher,clen,plain,sizeof plain,&plen)!=ARCHIV_OK)return 1;
    printf("decifrado: %.*s\n",(int)plen,plain);
    return 0;
}
