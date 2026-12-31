#!/usr/bin/env python3
"""Retired: weather data now comes only from the authenticated iPhone shortcut.
No network access, serial open, or weather command is performed by this tool.
Use watchy_usb_sync.py for independent time synchronization.
"""
MESSAGE='Weather USB is retired: use BangleDumpWeather on the paired iPhone.'
def fetch(*args,**kwargs):raise RuntimeError(MESSAGE)
def push(*args,**kwargs):raise RuntimeError(MESSAGE)
def deliver(*args,**kwargs):raise RuntimeError(MESSAGE)
def main():raise SystemExit(MESSAGE)
if __name__=='__main__':main()
