  for(float roll: {0.0f,20.0f,60.0f}){ float prev=0, maxj=0; bool first=true;
    for(int k=0;k<=900;++k){ float pp=k*0.1f; float a[3],b[3],c[3]; cam(30,pp,roll,1,a,b,c); dksnake::Level(a,b,c);
      float y=std::atan2(c[1],c[0])*57.29578f; if(!first){ float j=std::fabs(std::fmod(y-prev+540.0f,360.0f)-180.0f); if(j>maxj) maxj=j;} prev=y; first=false; }
    std::printf("sweep pitch 0..90 roll %.0f: largest heading step per 0.1 degree of pitch = %.3f degrees, end heading %.2f\n",roll,maxj,prev);
    if(maxj>1.0f) ++fails; }
