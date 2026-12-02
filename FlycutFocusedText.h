#ifndef FlycutFocusedText_h
#define FlycutFocusedText_h

#import <Foundation/Foundation.h>
#import <ApplicationServices/ApplicationServices.h>
#import "FlycutMenuShortcuts.h"

// An app whose own menu command is on the plain-text hotkey's keys keeps them while a list of
// items or a password field has its keyboard focus, or while the clipboard holds no text and no
// editable text has that focus, unless the clipboard holds plain text alone (FlycutMenuShortcuts.h,
// AppController.m): the Finder's "Paste Item Exactly" puts
// the clipboard into a folder as a new file, also while a file is being renamed, so in its
// rename field the keys go to Flycut's paste. Elsewhere, with text on the clipboard, they go to
// Flycut's paste too: Microsoft Word's document shows Accessibility no text at all, and Word's
// own command on these keys ("Paste and Match Formatting", Word's Merge Formatting) keeps bold
// and italic; Word also reports no focused element for a while after its launch and after each
// switch back to it, so a focus that cannot be read takes Flycut's paste too while the clipboard
// holds text. Flycut asks the focused element for its subrole, whether its value can be set, its
// role and the names of its attributes; never for the value, a title or any other text, of no
// element. The focus read asks the application element only for its focused element; the menu
// read asks it only for its menu bar (FlycutMenuShortcuts.h).
//
// The role comes only for a value that can be set: a browser may switch on its accessibility
// support (more CPU and memory, for as long as it runs) when asked for the role of its page
// view, while asking for the subrole, whether the value can be set or for the attribute names
// does not. Reading the application element's role has the same effect, so it is never read.

// What has the keyboard focus, as far as the plain-text hotkey is concerned.
typedef NS_ENUM(NSInteger, FlycutFocusKind) {
	// Nothing, or no answer in time: like Other (Word right after its launch or a switch back).
	FlycutFocusUnreadable = 0,
	FlycutFocusPassword,
	// A list of items: a file list, icons, a table, a column browser, a gallery.
	FlycutFocusCollection,
	// Text one can type in.
	FlycutFocusText,
	// Anything else: a document that shows Accessibility no text, a web page, a button.
	FlycutFocusOther,
};

// A password field: its subrole alone rules it out, before anything else is asked.
static inline BOOL FlycutFocusSubroleIsSecure(id subrole)
{
	return [subrole isKindOfClass:[NSString class]] && [subrole isEqualToString:(NSString *)kAXSecureTextFieldSubrole];
}

// The roles of text one can type in. AppKit, WebKit and Chromium give text fields, search
// fields and inputs on web pages AXTextField, multi-line text and editable regions of web
// pages AXTextArea, and an editable web document (a mail being written) AXWebArea.
static inline BOOL FlycutFocusRoleMayTakeText(id role)
{
	if ( ![role isKindOfClass:[NSString class]] )
		return NO;
	return [role isEqualToString:(NSString *)kAXTextFieldRole] || [role isEqualToString:(NSString *)kAXTextAreaRole] ||
	       [role isEqualToString:(NSString *)kAXComboBoxRole] || [role isEqualToString:@"AXWebArea"];
}

// A list of items lists one of these among its attribute names: AppKit's outline and table
// views (the Finder's file list) AXSelectedRows and AXColumns, its collection views and lists
// AXSelectedChildren, its column browser AXColumns, a grid of cells AXSelectedCells; Microsoft
// Word's start gallery AXSelectedChildren. Its text fields, text views, buttons, split and
// scroll views list none of them. Only the names are compared; the attributes are never read.
static inline BOOL FlycutFocusNamesListCollection(NSArray *names)
{
	for ( NSString *name in @[(NSString *)kAXSelectedChildrenAttribute, (NSString *)kAXSelectedRowsAttribute,
	                          (NSString *)kAXSelectedCellsAttribute, (NSString *)kAXColumnsAttribute] )
		if ( [names containsObject:name] )
			return YES;
	return NO;
}

// Reads the focused element of an application element and says what it is. Five requests at
// most, one after the other, each waiting at most FlycutMenuScanMessagingTimeout for the app
// (FlycutAXReadMenuValues sets it): the focused element; its subrole (a password field ends the
// read); whether its value can be set; only if it can, its role (a text role ends the read); and
// the names of its attributes. A request that gets no answer makes it unreadable; a value whose
// question fails counts as one that cannot be set. Runs off the main thread.
static inline FlycutFocusKind FlycutAXFocusedElementKind(AXUIElementRef application)
{
	NSArray *focus = FlycutAXReadMenuValues((id)application, @[(NSString *)kAXFocusedUIElementAttribute], NULL);
	id element = [focus count] == 1 ? focus[0] : nil;
	if ( element == nil || element == [NSNull null] || CFGetTypeID((CFTypeRef)element) != AXUIElementGetTypeID() )
		return FlycutFocusUnreadable;
	NSArray *subrole = FlycutAXReadMenuValues(element, @[(NSString *)kAXSubroleAttribute], NULL);
	if ( [subrole count] != 1 )
		return FlycutFocusUnreadable;
	if ( FlycutFocusSubroleIsSecure(subrole[0]) )
		return FlycutFocusPassword;
	Boolean settable = false;
	if ( AXUIElementIsAttributeSettable((AXUIElementRef)element, kAXValueAttribute, &settable) == kAXErrorSuccess && settable ) {
		NSArray *role = FlycutAXReadMenuValues(element, @[(NSString *)kAXRoleAttribute], NULL);
		if ( [role count] != 1 )
			return FlycutFocusUnreadable;
		if ( FlycutFocusRoleMayTakeText(role[0]) )
			return FlycutFocusText;
	}
	CFArrayRef names = NULL;
	if ( AXUIElementCopyAttributeNames((AXUIElementRef)element, &names) != kAXErrorSuccess || names == NULL )
		return FlycutFocusUnreadable;
	BOOL collection = FlycutFocusNamesListCollection((NSArray *)names);
	CFRelease(names);
	return collection ? FlycutFocusCollection : FlycutFocusOther;
}

// Whether Flycut's paste gets the keys while the app in front has its own command on them and
// the clipboard holds more than plain text alone: in editable text always (a picture or files
// give the alert sound there, as in any app, rather than the Finder's Paste Item Exactly in its
// rename field); in anything that is no list and no password field, also a focus that cannot be
// read, while the clipboard holds text.
static inline BOOL FlycutFocusTakesPlainPaste(FlycutFocusKind kind, BOOL clipboardHoldsText)
{
	return kind == FlycutFocusText ||
	       ((kind == FlycutFocusOther || kind == FlycutFocusUnreadable) && clipboardHoldsText);
}

#endif
