try:
    import __pypy__  # ty: ignore[import-not-found]
except ImportError:
    __pypy__ = None

if __pypy__:
    from medatetime._pure import (
        TZFixedOffset,
        from_rfc3339_string as from_string,
        from_timestamp as fromtimestamp,
        from_utctimestamp as utcfromtimestamp,
        now,
        now_to_string,
        to_rfc3339_string as to_string,
        utcnow,
        utcnow_to_string,
    )
else:
    from medatetime.rfc3339 import (  # ty: ignore[import-not-found]
        TZFixedOffset,
        from_rfc3339_string as from_string,
        from_timestamp as fromtimestamp,
        from_utctimestamp as utcfromtimestamp,
        now,
        now_to_string,
        to_rfc3339_string as to_string,
        utcnow,
        utcnow_to_string,
    )

__version__ = "0.0.17"

__all__ = ["TZFixedOffset", "from_string", "fromtimestamp", "now", "now_to_string", "to_string", "utcfromtimestamp", "utcnow", "utcnow_to_string"]
