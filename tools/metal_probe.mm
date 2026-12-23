#import <Metal/Metal.h>
#include <cstdio>
int main(){ @autoreleasepool {
 id<MTLDevice> d=MTLCreateSystemDefaultDevice();
 if(!d){puts("No Metal device");return 1;}
 puts(d.name.UTF8String);
 NSError *err=nil;
 auto lib=[d newLibraryWithSource:@"#include <metal_stdlib>\nkernel void probe(){}" options:nil error:&err];
 if(!lib){puts(err.description.UTF8String); return 2;}
 puts("Metal runtime shader OK");
}}
