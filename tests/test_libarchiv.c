#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "libarchiv.h"
int main(void){
    uint8_t plain[1000], cipher[1040], cipher2[1040], back[1000];
    uint8_t seed[32], seed2[32], bad[32]; size_t clen, clen2, plen; int i;
    for(i=0;i<1000;i++)plain[i]=(uint8_t)(i*37+11); /* inclui zeros */
    assert(archiv_cipher("Abc123",plain,sizeof plain,cipher,sizeof cipher,&clen,seed)==ARCHIV_OK);
    assert(clen==archiv_cipher_size(sizeof plain));
    /* convergente: mesmo conteudo + senha = mesma seed e mesma cifra */
    assert(archiv_cipher("Abc123",plain,sizeof plain,cipher2,sizeof cipher2,&clen2,seed2)==ARCHIV_OK);
    assert(clen==clen2&&!memcmp(seed,seed2,32)&&!memcmp(cipher,cipher2,clen));
    assert(archiv_seed(plain,sizeof plain,seed2)==ARCHIV_OK&&!memcmp(seed,seed2,32));
    /* round-trip */
    assert(archiv_decipher("Abc123",seed,cipher,clen,back,sizeof back,&plen)==ARCHIV_OK);
    assert(plen==sizeof plain&&!memcmp(back,plain,plen));
    /* senha errada, seed errada e adulteracao sao recusadas */
    assert(archiv_decipher("Xyz789",seed,cipher,clen,back,sizeof back,&plen)==ARCHIV_ERR_AUTH);
    memcpy(bad,seed,32); bad[0]^=1;
    assert(archiv_decipher("Abc123",bad,cipher,clen,back,sizeof back,&plen)==ARCHIV_ERR_AUTH);
    cipher[clen-1]^=1;
    assert(archiv_decipher("Abc123",seed,cipher,clen,back,sizeof back,&plen)==ARCHIV_ERR_AUTH);
    cipher[clen-1]^=1;
    /* vazio, buffer pequeno e argumentos */
    assert(archiv_cipher("Abc123","",0,cipher,sizeof cipher,&clen,seed)==ARCHIV_OK);
    assert(archiv_decipher("Abc123",seed,cipher,clen,back,sizeof back,&plen)==ARCHIV_OK&&plen==0);
    assert(archiv_cipher("Abc123",plain,sizeof plain,cipher,10,&clen,seed)==ARCHIV_ERR_SPACE);
    assert(clen==archiv_cipher_size(sizeof plain));
    assert(archiv_cipher("",plain,1,cipher,sizeof cipher,&clen,seed)==ARCHIV_ERR_ARG);
    puts("test_libarchiv: OK");
    return 0;
}
