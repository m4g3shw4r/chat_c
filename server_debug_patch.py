import re
content = open('server.c').read()
content = content.replace(
    'for(;;){',
    'for(;;){\n    fprintf(stderr,"[poll] waiting nc=%d\\n",nc);fflush(stderr);',
    1
)
content = content.replace(
    'if(pfds[0].revents&POLLIN){',
    'fprintf(stderr,"[poll] rdy=%d pfds0_rev=%d\\n",rdy,pfds[0].revents);fflush(stderr);\n        if(pfds[0].revents&POLLIN){'
)
content = content.replace(
    'if(pfds[i+1].revents&(POLLIN|POLLHUP|POLLERR)){',
    'fprintf(stderr,"[poll] client[%d] revents=%d\\n",i,pfds[i+1].revents);fflush(stderr);\n            if(pfds[i+1].revents&(POLLIN|POLLHUP|POLLERR)){'
)
open('server.c','w').write(content)
print('done')
