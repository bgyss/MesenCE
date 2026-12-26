using System;
using System.Collections;
using System.Collections.Generic;
using System.Collections.Specialized;

namespace Mesen.Utilities
{
	public interface IVirtualListItem
	{
		/// <summary>Position of the item in its list</summary>
		int Index { get; }
	}

	/// <summary>
	/// Read-only list that creates an item each time a control asks for it, instead of containing all of them.
	/// For controls that only use the rows that they display: e.g. a memory of 4 MB is a list of 4 million addresses.
	/// </summary>
	public class VirtualList<T> : IList, IReadOnlyList<T>, INotifyCollectionChanged where T : class, IVirtualListItem
	{
		private readonly Func<int, T> _createItem;

		public event NotifyCollectionChangedEventHandler? CollectionChanged;

		public int Count { get; private set; }

		public T this[int index]
		{
			get
			{
				if(index < 0 || index >= Count) {
					throw new ArgumentOutOfRangeException(nameof(index));
				}
				return _createItem(index);
			}
		}

		public VirtualList(Func<int, T> createItem)
		{
			_createItem = createItem;
		}

		public void SetCount(int count)
		{
			if(Count != count) {
				Count = count;
				CollectionChanged?.Invoke(this, new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Reset));
			}
		}

		public int IndexOf(object? value)
		{
			return value is T item && item.Index < Count ? item.Index : -1;
		}

		public bool Contains(object? value)
		{
			return IndexOf(value) >= 0;
		}

		public void CopyTo(Array array, int index)
		{
			foreach(T item in this) {
				array.SetValue(item, index++);
			}
		}

		public IEnumerator<T> GetEnumerator()
		{
			for(int i = 0; i < Count; i++) {
				yield return _createItem(i);
			}
		}

		IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();

		bool ICollection.IsSynchronized => false;
		object ICollection.SyncRoot => this;

		bool IList.IsFixedSize => false;
		bool IList.IsReadOnly => true;
		object? IList.this[int index]
		{
			get => this[index];
			set => throw new NotSupportedException();
		}

		int IList.Add(object? value) => throw new NotSupportedException();
		void IList.Clear() => throw new NotSupportedException();
		void IList.Insert(int index, object? value) => throw new NotSupportedException();
		void IList.Remove(object? value) => throw new NotSupportedException();
		void IList.RemoveAt(int index) => throw new NotSupportedException();
	}
}
