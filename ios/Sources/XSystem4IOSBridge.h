#ifndef XSYSTEM4_IOS_APP_BRIDGE_H
#define XSYSTEM4_IOS_APP_BRIDGE_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

#ifdef __cplusplus
extern "C" {
#endif

void xsystem4_ios_send_key(int scancode, bool pressed);
void xsystem4_ios_send_right_click(void);
void xsystem4_ios_send_wheel(int deltaY);
void xsystem4_ios_finish_native_movie(void);
bool xsystem4_ios_unzip_to_dir(const char *zipPath, const char *destDir);

#ifdef __cplusplus
}
#endif

NS_ASSUME_NONNULL_END

#endif /* XSYSTEM4_IOS_APP_BRIDGE_H */
