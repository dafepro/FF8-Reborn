#pragma once
// The page staging buffer is shared across textures and only marked tiles
// have current pixels. Merge complete rectangles, never their bounding box.
template<int side,class Upload>
static void upload_regions(bool (&dirty)[side*side],Upload upload){
    for(int y=0;y<side;++y)for(int x=0;x<side;++x){
        if(!dirty[y*side+x])continue;
        int right=x+1;
        while(right<side&&dirty[y*side+right])++right;
        int bottom=y;
        while(bottom<side){
            int col=x;
            while(col<right&&dirty[bottom*side+col])++col;
            if(col<right)break;
            for(col=x;col<right;++col)dirty[bottom*side+col]=false;
            ++bottom;
        }
        upload(x,y,right-x,bottom-y);
    }
}
