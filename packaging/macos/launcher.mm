// Entry point of Archolos.app: prepares private copies of the Steam files, then becomes the engine.
// The copies are APFS clones, so they take almost no disk space. Steam files are only read.
#import <AppKit/AppKit.h>

#include <copyfile.h>
#include <cstdlib>
#include <unistd.h>

static NSFileManager* const fm = NSFileManager.defaultManager;

[[noreturn]] static void fail(NSString* title, NSString* text) {
  [NSApplication sharedApplication];
  [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
  [NSApp activateIgnoringOtherApps:YES];
  NSAlert* alert = [NSAlert new];
  alert.alertStyle      = NSAlertStyleCritical;
  alert.messageText     = title;
  alert.informativeText = text;
  [alert addButtonWithTitle:@"Закрыть"];
  [alert runModal];
  exit(1);
  }

static void makeDirectory(NSString* path) {
  NSError* error = nil;
  if(![fm createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:&error])
    fail(@"Не удалось создать папку игры", error.localizedDescription);
  }

static bool isUsed(NSString* file) {
  NSString* ext = file.pathExtension;
  if(![ext isEqualToString:@"vdf"] && ![ext isEqualToString:@"mod"])
    return false;
  // Windows plugins, their functions are implemented in the engine
  if([file isEqualToString:@"Union.vdf"])
    return false;
  for(NSString* prefix in @[@"GD3D11", @"KM_Plugins", @"KM_Patches", @"KM_Gamepad"])
    if([file hasPrefix:prefix])
      return false;
  return true;
  }

static bool isSame(NSString* a, NSString* b) {
  NSDictionary* x = [fm attributesOfItemAtPath:a error:nil];
  NSDictionary* y = [fm attributesOfItemAtPath:b error:nil];
  return x!=nil && y!=nil && x.fileSize==y.fileSize && [x.fileModificationDate isEqualToDate:y.fileModificationDate];
  }

// One DOS time tick later than KM_Textures.mod: the engine keeps the first of two files with the same date.
static bool fixFontDate(NSString* path) {
  NSFileHandle* f = [NSFileHandle fileHandleForUpdatingAtPath:path];
  if(f==nil || ![f seekToOffset:280 error:nil])
    return false;
  NSData*  data  = [f readDataUpToLength:4 error:nil];
  uint32_t stamp = 0;
  if(data.length!=4)
    return false;
  [data getBytes:&stamp length:4];
  if(stamp!=0xEC210000)
    return false;
  stamp += 1;
  const bool ok = [f seekToOffset:280 error:nil] && [f writeData:[NSData dataWithBytes:&stamp length:4] error:nil];
  return [f closeAndReturnError:nil] && ok;
  }

static void copyArchive(NSString* from, NSString* to) {
  // through a temporary name, so that an interrupted copy is never used
  NSString* tmp = [to stringByAppendingString:@".part"];
  [fm removeItemAtPath:tmp error:nil];
  if(copyfile(from.fileSystemRepresentation, tmp.fileSystemRepresentation, nullptr, COPYFILE_CLONE)!=0)
    fail(@"Не удалось подготовить файлы игры",
         [NSString stringWithFormat:@"%@: %s", from.lastPathComponent, strerror(errno)]);
  if([to.lastPathComponent isEqualToString:@"KM_FontsRU.vdf"]) {
    NSDate* date = [fm attributesOfItemAtPath:from error:nil].fileModificationDate;
    [fm setAttributes:@{NSFilePosixPermissions: @0644} ofItemAtPath:tmp error:nil];
    if(!fixFontDate(tmp))
      fail(@"Неизвестная версия русских шрифтов", @"Файл KM_FontsRU.vdf отличается от проверенного. Нужна новая версия приложения.");
    [fm setAttributes:@{NSFileModificationDate: date} ofItemAtPath:tmp error:nil];
    }
  if(rename(tmp.fileSystemRepresentation, to.fileSystemRepresentation)!=0)
    fail(@"Не удалось подготовить файлы игры", @(strerror(errno)));
  }

int main() {
  @autoreleasepool {
    NSDictionary* env     = NSProcessInfo.processInfo.environment;
    NSString*     support = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject;
    NSString*     root    = env[@"ARCHOLOS_HOME"] ?: [support stringByAppendingPathComponent:@"Archolos"];
    NSString*     source  = env[@"ARCHOLOS_SOURCE"] ?:
        [support stringByAppendingPathComponent:@"Steam/steamapps/common/TheChroniclesOfMyrtana"];
    NSString*     from    = [source stringByAppendingPathComponent:@"Data"];
    NSString*     game    = [root   stringByAppendingPathComponent:@"Game"];
    NSString*     data    = [game   stringByAppendingPathComponent:@"Data"];

    for(NSString* i in @[@"KM_Scripts.mod", @"KM_ScriptsRU.mod", @"KM_Worlds.mod", @"KM_FontsRU.vdf"])
      if(![fm fileExistsAtPath:[from stringByAppendingPathComponent:i]])
        fail(@"Игра не найдена",
             [NSString stringWithFormat:@"Установите The Chronicles of Myrtana: Archolos с русским языком в Steam и дождитесь конца загрузки.\n\nНет файла %@ в папке\n%@", i, from]);

    makeDirectory(data);
    makeDirectory([game stringByAppendingPathComponent:@"System"]);
    makeDirectory([game stringByAppendingPathComponent:@"_work/Data/Scripts/_compiled"]);
    makeDirectory([game stringByAppendingPathComponent:@"_work/Data/Scripts/Content/Cutscene"]);

    NSMutableArray<NSString*>* used = [NSMutableArray array];
    NSMutableArray<NSString*>* mods = [NSMutableArray array];
    for(NSString* i in [[fm contentsOfDirectoryAtPath:from error:nil] sortedArrayUsingSelector:@selector(compare:)])
      if(isUsed(i)) {
        NSString* a = [from stringByAppendingPathComponent:i];
        NSString* b = [data stringByAppendingPathComponent:i];
        if(!isSame(a,b))
          copyArchive(a,b);
        [used addObject:i];
        if([i.pathExtension isEqualToString:@"mod"])
          [mods addObject:i];
        }
    // archives that Steam has removed
    for(NSString* i in [fm contentsOfDirectoryAtPath:data error:nil])
      if(![used containsObject:i])
        [fm removeItemAtPath:[data stringByAppendingPathComponent:i] error:nil];

    NSString* ini = [NSString stringWithFormat:
        @"[INFO]\nTitle=Archolos\n[FILES]\nVDF=%@\nGame=Gothic\nOutputUnits=OU\n"
         "[SETTINGS]\nWorld=ARCHOLOS_MAINLAND.ZEN\nPlayer=PC_HERO\n", [mods componentsJoinedByString:@" "]];
    if(![ini writeToFile:[game stringByAppendingPathComponent:@"System/TheChroniclesOfMyrtana.ini"] atomically:YES
                encoding:NSUTF8StringEncoding error:nil])
      fail(@"Не удалось подготовить файлы игры", @"Нет доступа к папке System.");

    // defaults write org.archolos.native Hardcore -bool NO
    bool hardcore = [fm fileExistsAtPath:[from stringByAppendingPathComponent:@"KM_Patches_Hardcore.mod"]];
    if([NSUserDefaults.standardUserDefaults objectForKey:@"Hardcore"]!=nil)
      hardcore = hardcore && [NSUserDefaults.standardUserDefaults boolForKey:@"Hardcore"];
    setenv("OPENGOTHIC_ARCHOLOS_HARDCORE", hardcore ? "1" : "0", 1);

    // saves, settings and logs are written to the current directory
    NSString* profile = [root stringByAppendingPathComponent:hardcore ? @"Profile Hardcore" : @"Profile"];
    makeDirectory(profile);
    if(chdir(profile.fileSystemRepresentation)!=0)
      fail(@"Нет доступа к папке сохранений", profile);

    NSString*   engine = [NSBundle.mainBundle.executablePath.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"ArcholosEngine"];
    const char* argv[] = {engine.fileSystemRepresentation, "-g", game.fileSystemRepresentation, "-game:TheChroniclesOfMyrtana.ini",
                          "-window", "-rt", "0", "-gi", "0", "-bl", "0", nullptr};
    execv(argv[0], const_cast<char* const*>(argv));
    fail(@"Не удалось запустить игру", @(strerror(errno)));
    }
  }
